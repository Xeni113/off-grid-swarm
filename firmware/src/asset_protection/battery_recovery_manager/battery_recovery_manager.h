#ifndef ASSET_PROTECTION_BATTERY_RECOVERY_MANAGER_H
#define ASSET_PROTECTION_BATTERY_RECOVERY_MANAGER_H

#include "asset_protection/geo_types.h"
#include "asset_protection/nmea_parser.h"

#include <cstdint>
#include <string>

// ---------------------------------------------------------------------------
// Battery-critical recovery mode.
//
// When energy crosses into CRITICAL (3.0 V) or below:
//   1. Persist an emergency save state (NVS): last known position, fault and
//      tamper summary, timestamp — so recovery operations can find the node
//      even if it never wakes again.
//   2. Transmit ONE final telemetry packet (fault-flagged LOW_BATTERY) before
//      radio gating takes effect.
//   3. Enter low-power hibernation: deep sleep at the longest cadence, radio
//      off. If energy later recovers (solar), normal reporting resumes.
//
// The final-telemetry trigger is one-shot per critical episode to avoid
// burning the last 3% on repeated transmissions.
// ---------------------------------------------------------------------------

namespace ap {

struct EmergencySaveState {
    geo::Location lastPosition;
    gps::FixQuality lastFix = gps::FixQuality::NO_FIX;
    uint32_t saveEpochS = 0;      // RTC/uptime seconds at save time
    uint8_t faultSummary = 0;     // fault flags snapshot
    uint8_t tamperSummary = 0;    // tamper flags snapshot
    bool valid = false;
};

class BatteryRecoveryManager {
public:
    BatteryRecoveryManager();

    // One-shot final-telemetry decision. Returns true exactly once per
    // critical episode (until energy recovers above the exit threshold).
    bool shouldSendFinalTelemetry(bool criticalNow, bool recovered);

    // Persist the emergency save state (rate-limited; called at CRITICAL entry
    // and again on major state changes).
    void saveEmergencyState(const EmergencySaveState& state);

    // Load the last persisted save state.
    bool loadEmergencyState(EmergencySaveState& out) const;

    // Hibernation cadence at energy levels (matches POWER_MANAGEMENT.md).
    // Returns wake interval ms.
    uint32_t hibernationIntervalMs(bool critical, bool brownoutGuard) const {
        return 3600000; // 1 h minimum wake; radio off below CONSERVE
    }

    bool finalPacketSent() const { return _finalSent; }
    void resetFinalFlag() { _finalSent = false; }

private:
    bool _finalSent = false;
};

} // namespace ap

#endif // ASSET_PROTECTION_BATTERY_RECOVERY_MANAGER_H
