#include "asset_protection/nmea_parser.h"

#include <cstdio>
#include <vector>

namespace gps {

namespace {

// Split on commas, preserving empty fields.
std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == ',') {
            out.push_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    return out;
}

} // namespace

bool NmeaParser::checksumValid(const std::string& sentence, size_t starPos) {
    // Checksum is the 2 hex chars after '*'. XOR of bytes between '$' and '*'.
    if (starPos == std::string::npos || starPos + 3 > sentence.size()) return false;
    uint8_t computed = 0;
    for (size_t i = 1; i < starPos; ++i) {
        computed ^= static_cast<uint8_t>(sentence[i]);
    }
    unsigned parsed = 0;
    if (std::sscanf(sentence.c_str() + starPos + 1, "%2x", &parsed) != 1) return false;
    return static_cast<uint8_t>(parsed) == computed;
}

bool NmeaParser::parseLatLon(const std::string& latStr, char ns,
                             const std::string& lonStr, char ew,
                             double& latOut, double& lonOut) {
    if (latStr.empty() || lonStr.empty()) return false;
    double latRaw = 0.0, lonRaw = 0.0;
    if (std::sscanf(latStr.c_str(), "%lf", &latRaw) != 1) return false;
    if (std::sscanf(lonStr.c_str(), "%lf", &lonRaw) != 1) return false;
    // NMEA ddmm.mmmm -> degrees = dd, minutes = mm.mmmm
    double latDeg = std::floor(latRaw / 100.0);
    double latMin = latRaw - latDeg * 100.0;
    latOut = latDeg + latMin / 60.0;
    double lonDeg = std::floor(lonRaw / 100.0);
    double lonMin = lonRaw - lonDeg * 100.0;
    lonOut = lonDeg + lonMin / 60.0;
    if (ns == 'S' || ns == 's') latOut = -latOut;
    if (ew == 'W' || ew == 'w') lonOut = -lonOut;
    return geo::Location::isValidLat(latOut) && geo::Location::isValidLon(lonOut);
}

NmeaResult NmeaParser::parse(const std::string& sentence) const {
    NmeaResult result;
    if (sentence.empty() || sentence[0] != '$') return result;

    const size_t starPos = sentence.find('*');
    if (!checksumValid(sentence, starPos)) return result;
    result.sentence_ok = true;

    // Trim the checksum tail before splitting.
    std::string body = (starPos == std::string::npos) ? sentence
                                                      : sentence.substr(0, starPos);
    std::vector<std::string> f = split(body);
    if (f.empty()) return result;

    const std::string& type = f[0];
    if (type == "$GPRMC" || type == "$GNRMC") {
        if (f.size() < 10) return result;
        if (f[2] != "A") return result; // status A = active fix
        double lat = 0.0, lon = 0.0;
        char ns = f[3].empty() ? '?' : f[3][0];
        char ew = f[5].empty() ? '?' : f[5][0];
        if (!parseLatLon(f[3], ns, f[5], ew, lat, lon)) return result;
        result.location = geo::Location{lat, lon, true};
        result.fix = FixQuality::GPS_FIX;
        result.parsed = true;
    } else if (type == "$GPGGA" || type == "$GNGGA") {
        if (f.size() < 7) return result;
        const int qual = std::atoi(f[6].c_str());
        if (qual < 1) return result; // no fix
        double lat = 0.0, lon = 0.0;
        char ns = f[2].empty() ? '?' : f[2][0];
        char ew = f[4].empty() ? '?' : f[4][0];
        if (!parseLatLon(f[2], ns, f[4], ew, lat, lon)) return result;
        result.location = geo::Location{lat, lon, true};
        result.fix = (qual >= 2) ? FixQuality::DGPS_FIX : FixQuality::GPS_FIX;
        result.parsed = true;
    }
    return result;
}

} // namespace gps
