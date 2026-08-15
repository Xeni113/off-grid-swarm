#ifndef ASSET_PROTECTION_GEOFENCE_MANAGER_H
#define ASSET_PROTECTION_GEOFENCE_MANAGER_H

#include "asset_protection/geo_types.h"

#include <cstdint>

// ---------------------------------------------------------------------------
// Geofence security.
//
// Config: deployment location + allowed radius. Every wake, the position
// source (GPS when fitted; otherwise UNKNOWN) is evaluated:
//   INSIDE  - within radius
//   BREACH  - beyond radius (latched with hysteresis; clear needs 3 samples
//             inside (radius - hysteresisMargin))
//   UNKNOWN - no position source / no fix: never a false breach, but the
//             absence of position during a tamper alarm is itself evidence.
//
// A latched breach raises the mesh alarm cadence and sets FAULT_GEOFENCE.
// ---------------------------------------------------------------------------

namespace ap {

class GeofenceManager {
public:
    enum class Zone : uint8_t {
        INSIDE = 0,
        BREACH = 1,
        UNKNOWN = 2,
    };

    struct Config {
        geo::Location deployment; // must be .valid to enable the geofence
        double radiusM = 500.0;
        double hysteresisMarginM = 50.0; // clear only inside (radius - margin)
        uint8_t clearSamples = 3;        // consecutive inside samples to clear
    };

    GeofenceManager();

    void setConfig(const Config& c) { _cfg = c; }
    const Config& config() const { return _cfg; }

    // Feed the current position. Returns the resulting zone.
    Zone feedPosition(const geo::Location& pos);

    Zone zone() const { return _zone; }
    double distanceMeters() const { return _lastDistanceM; }
    bool isBreached() const { return _zone == Zone::BREACH; }

    // Re-arm after operator confirmation (persisted by the caller).
    void clearBreach() {
        _zone = Zone::INSIDE;
        _insideCount = 0;
    }

    // Restore a latched breach across reboot (position may be UNKNOWN at boot).
    void restoreBreach() {
        _zone = Zone::BREACH;
        _insideCount = 0;
    }

private:
    Config _cfg;
    Zone _zone = Zone::UNKNOWN;
    double _lastDistanceM = -1.0;
    uint8_t _insideCount = 0;
};

} // namespace ap

#endif // ASSET_PROTECTION_GEOFENCE_MANAGER_H
