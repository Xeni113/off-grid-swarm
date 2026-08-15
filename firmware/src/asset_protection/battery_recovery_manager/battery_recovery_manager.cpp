#include "asset_protection/battery_recovery_manager/battery_recovery_manager.h"

#if defined(TARGET_ESP32)
#include <Preferences.h>
#else
#include "mocks/Preferences.h"
#endif

#include <cstdio>

namespace ap {

namespace {
constexpr const char* NS = "batt_recov";
constexpr const char* KEY_STATE = "emergency";
}

BatteryRecoveryManager::BatteryRecoveryManager() {}

bool BatteryRecoveryManager::shouldSendFinalTelemetry(bool criticalNow, bool recovered) {
    if (criticalNow && !_finalSent) {
        _finalSent = true;
        return true;
    }
    // Recover above the exit threshold re-arms the one-shot.
    if (recovered) {
        _finalSent = false;
    }
    return false;
}

void BatteryRecoveryManager::saveEmergencyState(const EmergencySaveState& state) {
    Preferences prefs;
    if (!prefs.begin(NS, false)) return;
    char buf[128];
    snprintf(buf, sizeof(buf), "%.6f,%.6f,%u,%lu,%u,%u",
             state.lastPosition.lat, state.lastPosition.lon, (unsigned)state.lastFix,
             (unsigned long)state.saveEpochS, (unsigned)state.faultSummary,
             (unsigned)state.tamperSummary);
    prefs.putString(KEY_STATE, buf);
    prefs.end();
}

bool BatteryRecoveryManager::loadEmergencyState(EmergencySaveState& out) const {
    Preferences prefs;
    if (!prefs.begin(NS, true)) return false;
    std::string s(prefs.getString(KEY_STATE, "").c_str());
    prefs.end();
    if (s.empty()) return false;

    double lat = 0.0, lon = 0.0;
    unsigned fix = 0;
    unsigned long epoch = 0;
    unsigned fault = 0, tamper = 0;
    if (sscanf(s.c_str(), "%lf,%lf,%u,%lu,%u,%u",
               &lat, &lon, &fix, &epoch, &fault, &tamper) != 6) {
        return false;
    }
    out.lastPosition = geo::Location{lat, lon, geo::Location::isValidLat(lat) &&
                                               geo::Location::isValidLon(lon)};
    out.lastFix = (gps::FixQuality)fix;
    out.saveEpochS = (uint32_t)epoch;
    out.faultSummary = (uint8_t)fault;
    out.tamperSummary = (uint8_t)tamper;
    out.valid = true;
    return true;
}

} // namespace ap
