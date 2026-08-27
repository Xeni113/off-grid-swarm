#ifndef LINK_ADAPTATION_H
#define LINK_ADAPTATION_H

// Adaptive LoRa link optimization — firmware port.
//
// SOURCE OF TRUTH: simulation/link_adaptation.py (the repository's adaptive
// SF / TX-power decision engine). This file is a faithful C++ port: the same
// operating points (SAVE SF7/+14, MID SF9/+20, BOOST SF12/+22), the same
// hysteresis band and anti-oscillation rules (MIN_CONSECUTIVE evaluations,
// MIN_HOLD_MS between applied changes, first change exempt), and the same
// metric feed (RSSI/SNR/ETX/retries/samples). The SF set {7,9,12} and power
// set {+14,+20,+22} dBm come from the repository's field-test template.
//
// Parity is enforced by tests/link_adaptation_parity/: the simulator
// generates the expected decisions for deterministic metric sequences; the
// native test suite replays the identical inputs against this engine and
// must reproduce every decision. See docs/LINK_ADAPTATION_REPORT.md.
//
// Firmware-side knowledge horizon (documented, does not change the decision
// math): RSSI/SNR are fed from the last observed frame on the target link
// when known, else the unknown defaults; `retries` is 0 until an ACK layer
// exists (same documented horizon as FADCR's successes-only ETX). The
// engine itself is a pure function of (metrics, now_ms) and its own state.
//
// Embedded constraints: no heap, no dynamic allocation, fixed state; a
// single instance lives in LoRaManager. Time is milliseconds (firmware
// convention; the sim uses ms too for this engine).

#include <cstdint>

namespace linkadapt {

// ---------------------------------------------------------------------------
// Tunable parameters — byte-for-byte from simulation/link_adaptation.py.
// ---------------------------------------------------------------------------
enum Mode { MODE_SAVE = 0, MODE_MID = 1, MODE_BOOST = 2 };

constexpr uint8_t SF_SAVE   = 7;
constexpr uint8_t SF_MID    = 9;
constexpr uint8_t SF_BOOST  = 12;
constexpr int8_t  PWR_SAVE  = 14;   // dBm
constexpr int8_t  PWR_MID   = 20;   // dBm
constexpr int8_t  PWR_BOOST = 22;   // dBm (protocol max)

constexpr float   RSSI_STRONG = -100.0f;   // at/above this => strong link
constexpr float   RSSI_WEAK   = -125.0f;   // below this => weak link
constexpr float   SNR_STRONG  = 6.0f;      // at/above this => strong link
constexpr float   ETX_SAVE_MAX  = 1.5f;    // well-observed link <= this => strong
constexpr float   ETX_DEGRADED  = 3.0f;    // FADCR constant (fadcr_router.h)
constexpr uint32_t MIN_HOLD_MS     = 600000u; // 10 min between applied changes
constexpr int     MIN_CONSECUTIVE = 3;        // target must persist N evaluations
constexpr int     MIN_SAMPLES_SAVE = 4;       // observation confidence for ETX-SAVE

// ---------------------------------------------------------------------------
// LinkMetrics — one evaluation input (mirrors LinkMetrics in the sim).
// ---------------------------------------------------------------------------
struct LinkMetrics {
    float   rssiDbm   = -120.0f;   // -120 = unknown (FADCR unknown-link default)
    float   snrDb     = 0.0f;      // 0 = unknown
    float   etx       = 1.0f;      // FADCR ETX (optimistic 1.0 for unknown links)
    int     retries   = 0;         // per-link failure count (0 until an ACK layer)
    int     samples   = 0;         // observed outcomes for this link
};

// ---------------------------------------------------------------------------
// LinkAdaptationEngine — stateful selector with hysteresis. A pure port of
// the sim's LinkAdaptationEngine.evaluate(); see the Python docstring for
// the full decision table.
// ---------------------------------------------------------------------------
class LinkAdaptationEngine {
public:
    LinkAdaptationEngine() { reset(SF_MID, PWR_MID); }

    // Accessors.
    Mode    mode()   const { return _mode; }
    uint8_t sf()     const { return _sf; }
    int8_t  power()  const { return _power; }
    uint32_t lastChangeMs() const { return _lastChangeMs; }
    uint32_t changes() const { return _changes; }

    // One evaluation. Returns true when the operating point changed.
    // Target selection (hysteresis band):
    //   BOOST: rssi < RSSI_WEAK  OR  etx >= ETX_DEGRADED  OR  retries > 0
    //   SAVE:  rssi >= RSSI_STRONG  OR  snr >= SNR_STRONG  OR
    //          (samples >= MIN_SAMPLES_SAVE AND etx <= ETX_SAVE_MAX)
    //   else MID.
    // Anti-oscillation: the target must differ from the current mode for
    // MIN_CONSECUTIVE consecutive evaluations AND MIN_HOLD_MS must have
    // elapsed since the last applied change (the very first change is
    // exempt). A reversion to the current mode resets the pending counter.
    bool evaluate(const LinkMetrics& m, uint32_t nowMs) {
        Mode target;
        if (m.rssiDbm < RSSI_WEAK || m.etx >= ETX_DEGRADED || m.retries > 0) {
            target = MODE_BOOST;
        } else if (m.rssiDbm >= RSSI_STRONG || m.snrDb >= SNR_STRONG
                   || (m.samples >= MIN_SAMPLES_SAVE && m.etx <= ETX_SAVE_MAX)) {
            target = MODE_SAVE;
        } else {
            target = MODE_MID;
        }

        if (target == _mode) {
            _pending = 0;
            _pendingMode = MODE_MID;
            return false;
        }

        if (_changes > 0 && (nowMs - _lastChangeMs) < MIN_HOLD_MS) {
            return false;
        }

        if (target != _pendingMode) {
            _pendingMode = target;
            _pending = 1;
        } else {
            ++_pending;
        }
        if (_pending < MIN_CONSECUTIVE) {
            return false;
        }

        _mode = target;
        _sf = sfOf(target);
        _power = powerOf(target);
        _lastChangeMs = nowMs;
        ++_changes;
        _pending = 0;
        _pendingMode = MODE_MID;
        return true;
    }

    void reset(uint8_t sf, int8_t power) {
        _sf = sf;
        _power = power;
        _mode = modeOf(sf, power);
        _lastChangeMs = 0;
        _changes = 0;
        _pending = 0;
        _pendingMode = MODE_MID;
    }

private:
    static uint8_t sfOf(Mode mode) {
        switch (mode) {
            case MODE_SAVE:  return SF_SAVE;
            case MODE_BOOST: return SF_BOOST;
            default:         return SF_MID;
        }
    }
    static int8_t powerOf(Mode mode) {
        switch (mode) {
            case MODE_SAVE:  return PWR_SAVE;
            case MODE_BOOST: return PWR_BOOST;
            default:         return PWR_MID;
        }
    }
    // Map an operating point to its mode. Only the three canonical points are
    // recognized; anything else (e.g. a provisioned SF10) is MID - the engine
    // starts there and adjusts per the observed metrics.
    static Mode modeOf(uint8_t sf, int8_t power) {
        if (sf == SF_SAVE && power == PWR_SAVE) return MODE_SAVE;
        if (sf == SF_BOOST && power == PWR_BOOST) return MODE_BOOST;
        return MODE_MID;
    }

    uint8_t _sf;
    int8_t _power;
    Mode _mode;
    uint32_t _lastChangeMs;
    uint32_t _changes;       // 0 = never changed (first change exempt from hold)
    int _pending;            // consecutive evaluations of a differing target
    Mode _pendingMode;
};

} // namespace linkadapt

#endif // LINK_ADAPTATION_H
