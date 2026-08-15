#ifndef ASSET_PROTECTION_GEO_TYPES_H
#define ASSET_PROTECTION_GEO_TYPES_H

#include <algorithm>
#include <cmath>
#include <cstdint>

// ---------------------------------------------------------------------------
// Shared geographic primitives for the asset-protection subsystem.
// Pure, dependency-free, unit-testable on native.
// ---------------------------------------------------------------------------

namespace geo {

struct Location {
    double lat = 0.0;   // degrees, +N
    double lon = 0.0;   // degrees, +E
    bool valid = false; // false = position unknown (no fix / no GPS fitted)

    static Location invalid() { return Location{0.0, 0.0, false}; }

    static bool isValidLat(double lat) { return lat >= -90.0 && lat <= 90.0; }
    static bool isValidLon(double lon) { return lon >= -180.0 && lon <= 180.0; }

    bool isReasonable() const {
        return valid && isValidLat(lat) && isValidLon(lon);
    }
};

constexpr double EARTH_RADIUS_M = 6371000.0;
// Named DEG2RAD (not DEG_TO_RAD) to avoid the Arduino.h macro of that name.
constexpr double DEG2RAD = 3.14159265358979323846 / 180.0;

// Great-circle distance in meters (haversine). Invalid inputs return -1.
inline double distanceMeters(const Location& a, const Location& b) {
    if (!a.isReasonable() || !b.isReasonable()) return -1.0;
    const double dLat = (b.lat - a.lat) * DEG2RAD;
    const double dLon = (b.lon - a.lon) * DEG2RAD;
    const double sLat = std::sin(dLat / 2.0);
    const double sLon = std::sin(dLon / 2.0);
    const double h = sLat * sLat +
                     std::cos(a.lat * DEG2RAD) * std::cos(b.lat * DEG2RAD) *
                     sLon * sLon;
    return 2.0 * EARTH_RADIUS_M * std::asin(std::min(1.0, std::sqrt(h)));
}


// Initial bearing from a to b in degrees (0..360). Invalid inputs return -1.
inline double bearingDeg(const Location& a, const Location& b) {
    if (!a.isReasonable() || !b.isReasonable()) return -1.0;
    const double phi1 = a.lat * DEG2RAD;
    const double phi2 = b.lat * DEG2RAD;
    const double dLon = (b.lon - a.lon) * DEG2RAD;
    const double y = std::sin(dLon) * std::cos(phi2);
    const double x = std::cos(phi1) * std::sin(phi2) -
                     std::sin(phi1) * std::cos(phi2) * std::cos(dLon);
    double brg = std::atan2(y, x) / DEG2RAD;
    if (brg < 0.0) brg += 360.0;
    return brg;
}

} // namespace geo

#endif // ASSET_PROTECTION_GEO_TYPES_H
