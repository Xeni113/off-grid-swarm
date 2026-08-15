#ifndef ASSET_PROTECTION_GPS_INTERFACE_H
#define ASSET_PROTECTION_GPS_INTERFACE_H

#include "asset_protection/geo_types.h"
#include "asset_protection/nmea_parser.h"

#include <cstdint>

// ---------------------------------------------------------------------------
// GPS serial interface (optional hardware — not in the V1 BOM).
//
// Reads NMEA sentences from the GPS UART (HAL::GPS_UART_RX/TX), parses them
// with NmeaParser, and exposes the latest valid fix. Without GPS hardware
// fitted, poll() simply returns false and the geofence reports UNKNOWN — the
// system still detects theft/drift from IMU + neighbor/RSSI evidence.
// ---------------------------------------------------------------------------

namespace ap {

class GpsInterface {
public:
    bool begin();
    // Returns true when a NEW valid fix has arrived since the last poll.
    bool poll(geo::Location& out, gps::FixQuality& fix, uint32_t nowMs);

    // Last fix even if not new (for last-seen tracking).
    bool lastFix(geo::Location& out, gps::FixQuality& fix) const;
    bool available() const { return _available; }

private:
    bool _available = false;
    geo::Location _lastLoc;
    gps::FixQuality _lastFix = gps::FixQuality::NO_FIX;
    bool _newFix = false;

    static constexpr size_t GPS_LINE_MAX = 96;
    char _line[GPS_LINE_MAX];
    size_t _lineLen = 0;
    gps::NmeaParser _parser;
};

} // namespace ap

#endif // ASSET_PROTECTION_GPS_INTERFACE_H
