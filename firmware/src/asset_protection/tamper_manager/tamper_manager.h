#ifndef ASSET_PROTECTION_TAMPER_MANAGER_H
#define ASSET_PROTECTION_TAMPER_MANAGER_H

#include "asset_protection/movement_analyzer/movement_analyzer.h"

#include <cstdint>

// ---------------------------------------------------------------------------
// Tamper detection.
//
// Inputs:
//   - enclosure switch state (reed/microswitch; LOW = lid closed) with debounce
//   - mounting contact state (optional; HIGH = mounted) OR an IMU tilt heuristic
//   - MovementAnalyzer events (rapid relocation / prolonged displacement)
//
// Output: a latched TamperFlag bitmask. Any latched flag raises the mesh alarm
// cadence (30 s) and appears as FAULT_TAMPER in telemetry. Flags clear only
// with hysteresis (explicit re-arm, not a single calm sample).
// ---------------------------------------------------------------------------

namespace ap {

class TamperManager {
public:
    enum TamperFlag : uint8_t {
        TAMPER_NONE = 0,
        TAMPER_ENCLOSURE_OPEN = 0x01,   // lid opened while deployed
        TAMPER_MOUNT_REMOVED = 0x02,    // node pulled from its mount
        TAMPER_MOVED = 0x04,            // rapid relocation / transport signature
        TAMPER_PROLONGED = 0x08,        // prolonged displacement
    };

    // IMU-based mounting-removal heuristic thresholds
    struct MountConfig {
        float mountTiltDeg = 0.0f;      // expected tilt when mounted (0 = upright)
        float mountTiltToleranceDeg = 25.0f; // deviation beyond this = removed
        uint32_t mountWindowMs = 10000; // sustained deviation required
    };

    TamperManager();

    void setMountConfig(const MountConfig& c) { _mount = c; }
    const MountConfig& mountConfig() const { return _mount; }

    // Feed the enclosure switch state each loop (state = LOW means closed).
    // Returns true if a debounced transition occurred.
    bool feedEnclosureSwitch(bool lidClosed, uint32_t nowMs);

    // Feed mounting evidence: either a contact switch or IMU tilt heuristic.
    void feedMounting(bool contactMounted, float tiltDeg, uint32_t nowMs);

    // Feed one movement sample; events are consumed into the latch.
    void feedMotion(float motionG, float tiltDeg, uint32_t nowMs);

    // Latched tamper flags (persisted; survives reset).
    uint8_t flags() const { return _flags; }

    // Alert = any tamper flag latched.
    bool isAlarmed() const { return _flags != TAMPER_NONE; }

    // Explicit re-arm after recovery (operator command or gateway).
    void clearFlags(uint8_t mask = 0xFF);

    // Persistence via an NVS-backed byte (hosted by the caller).
    void setPersistedFlags(uint8_t flags) { _flags = flags; }
    uint8_t persistedFlags() const { return _flags; }

private:
    uint8_t _flags = TAMPER_NONE;

    // Enclosure debounce
    bool _lastLidState = true;
    uint32_t _lidStableSinceMs = 0;
    bool _lidStableClosed = true;

    // Mounting heuristic
    MountConfig _mount;
    uint32_t _mountDeviationSinceMs = 0;

    MovementAnalyzer _analyzer;
};

} // namespace ap

#endif // ASSET_PROTECTION_TAMPER_MANAGER_H
