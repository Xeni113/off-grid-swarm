#ifndef ASSET_PROTECTION_NMEA_PARSER_H
#define ASSET_PROTECTION_NMEA_PARSER_H

#include "asset_protection/geo_types.h"

#include <cstdint>
#include <string>

// ---------------------------------------------------------------------------
// Minimal NMEA 0183 parser for the recovery/last-seen subsystem.
// Parses $GPRMC and $GPGGA sentences (the two that carry lat/lon and fix
// quality). Everything else is ignored. Pure and unit-testable.
//
// Supported sentences:
//   $GPRMC,hhmmss.ss,A,llll.lll,a,yyyyy.yyy,b,speed,course,ddmmyy,..*CS
//   $GPGGA,hhmmss.ss,llll.lll,a,yyyyy.yyy,b,qual,num,hdop,alt,M,..*CS
// ---------------------------------------------------------------------------

namespace gps {

enum class FixQuality : uint8_t {
    NO_FIX = 0,
    GPS_FIX = 1,
    DGPS_FIX = 2,
};

struct NmeaResult {
    geo::Location location;
    FixQuality fix = FixQuality::NO_FIX;
    bool parsed = false;      // a supported sentence was recognized
    bool sentence_ok = false; // checksum + field counts valid
};

class NmeaParser {
public:
    // Parse one full NMEA sentence (may include leading $ and trailing *CS).
    // Returns a result describing what was understood.
    NmeaResult parse(const std::string& sentence) const;

private:
    static bool checksumValid(const std::string& sentence, size_t starPos);
    static bool parseLatLon(const std::string& latStr, char ns,
                            const std::string& lonStr, char ew,
                            double& latOut, double& lonOut);
};

} // namespace gps

#endif // ASSET_PROTECTION_NMEA_PARSER_H
