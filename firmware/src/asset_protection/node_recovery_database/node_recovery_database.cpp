#include "asset_protection/node_recovery_database/node_recovery_database.h"

#include <cstdio>
#include <cstdlib>

#if defined(TARGET_ESP32)
#include <Arduino.h>
#include <Preferences.h>
#else
#include "mocks/Arduino.h"
#include "mocks/Preferences.h"
#endif

namespace ap {

namespace {
constexpr const char* NS = "asset_recov";
constexpr const char* KEY_NEIGHBORS = "neighbors";
constexpr const char* KEY_GPS = "gps_fix";
constexpr const char* KEY_TX = "last_tx";
constexpr const char* KEY_RX = "last_rx";
constexpr const char* KEY_GPS_TIME = "last_gps";
}

NodeRecoveryDatabase::NodeRecoveryDatabase() {}

bool NodeRecoveryDatabase::begin() {
    if (_prefs) return true;
    _prefs = new Preferences();
    return _prefs->begin(NS, false);
}

void NodeRecoveryDatabase::recordNeighbor(const std::string& origin, float rssiDbm,
                                          float snrDb, uint32_t nowMs) {
    for (size_t i = 0; i < _neighborCount; ++i) {
        if (_neighbors[i].origin == origin) {
            _neighbors[i].rssiDbm = rssiDbm;
            _neighbors[i].snrDb = snrDb;
            _neighbors[i].lastSeenMs = nowMs;
            ++_neighbors[i].count;
            _persistDirty = true;
            return;
        }
    }
    if (_neighborCount < MAX_NEIGHBORS) {
        _neighbors[_neighborCount].origin = origin;
        _neighbors[_neighborCount].rssiDbm = rssiDbm;
        _neighbors[_neighborCount].snrDb = snrDb;
        _neighbors[_neighborCount].lastSeenMs = nowMs;
        _neighbors[_neighborCount].count = 1;
        ++_neighborCount;
        _persistDirty = true;
        return;
    }
    // Table full: drop the oldest (lowest lastSeenMs).
    size_t oldest = 0;
    for (size_t i = 1; i < _neighborCount; ++i) {
        if (_neighbors[i].lastSeenMs < _neighbors[oldest].lastSeenMs) oldest = i;
    }
    _neighbors[oldest] = NeighborRecord{origin, rssiDbm, snrDb, nowMs, 1};
    _persistDirty = true;
}

bool NodeRecoveryDatabase::getNeighbor(const std::string& origin,
                                       NeighborRecord& out) const {
    for (size_t i = 0; i < _neighborCount; ++i) {
        if (_neighbors[i].origin == origin) {
            out = _neighbors[i];
            return true;
        }
    }
    return false;
}

void NodeRecoveryDatabase::getNeighborsSnapshot(NeighborRecord* out, size_t max) const {
    const size_t n = (max < _neighborCount) ? max : _neighborCount;
    for (size_t i = 0; i < n; ++i) out[i] = _neighbors[i];
}

void NodeRecoveryDatabase::recordGpsFix(const geo::Location& loc,
                                        gps::FixQuality fix, uint32_t nowMs) {
    if (_gpsCount < MAX_GPS_SNAPSHOTS) {
        _gps[_gpsCount] = GpsSnapshot{loc, fix, nowMs};
        ++_gpsCount;
    } else {
        _gps[_gpsHead] = GpsSnapshot{loc, fix, nowMs};
        _gpsHead = (_gpsHead + 1) % MAX_GPS_SNAPSHOTS;
    }
    _lastContact.lastGpsFixMs = nowMs;
    _persistDirty = true;
}

void NodeRecoveryDatabase::persist() {
    if (!_prefs || !_persistDirty) return;

    // Compact neighbor table: "origin,rssi,snr,lastSeenMs;..." single string.
    std::string nb;
    for (size_t i = 0; i < _neighborCount; ++i) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s,%.0f,%.1f,%lu;",
                 _neighbors[i].origin.c_str(), _neighbors[i].rssiDbm,
                 _neighbors[i].snrDb,
                 (unsigned long)_neighbors[i].lastSeenMs);
        nb += buf;
    }
    _prefs->putString(KEY_NEIGHBORS, String(nb.c_str()));

    // Latest GPS fix (recovery ops need the newest fix, not the whole ring).
    if (_gpsCount > 0) {
        const GpsSnapshot& latest = _gps[(_gpsHead + _gpsCount - 1) % MAX_GPS_SNAPSHOTS];
        char gbuf[64];
        snprintf(gbuf, sizeof(gbuf), "%.6f,%.6f,%u,%lu",
                 latest.location.lat, latest.location.lon, (unsigned)latest.fix,
                 (unsigned long)latest.timeMs);
        _prefs->putString(KEY_GPS, gbuf);
    }
    _prefs->putUInt(KEY_TX, _lastContact.lastTxMs);
    _prefs->putUInt(KEY_RX, _lastContact.lastRxMs);
    _prefs->putUInt(KEY_GPS_TIME, _lastContact.lastGpsFixMs);
    _persistDirty = false;
}

void NodeRecoveryDatabase::loadPersisted() {
    if (!_prefs) return;
    std::string nb(_prefs->getString(KEY_NEIGHBORS, "").c_str());
    if (!nb.empty()) {
        _neighborCount = 0;
        size_t start = 0;
        while (_neighborCount < MAX_NEIGHBORS) {
            size_t sep = nb.find(';', start);
            if (sep == std::string::npos) break;
            std::string entry = nb.substr(start, sep - start);
            size_t c1 = entry.find(',');
            size_t c2 = (c1 == std::string::npos) ? std::string::npos : entry.find(',', c1 + 1);
            size_t c3 = (c2 == std::string::npos) ? std::string::npos : entry.find(',', c2 + 1);
            if (c1 == std::string::npos || c2 == std::string::npos || c3 == std::string::npos) break;
            _neighbors[_neighborCount].origin = entry.substr(0, c1);
            _neighbors[_neighborCount].rssiDbm = (float)atof(entry.substr(c1 + 1, c2 - c1 - 1).c_str());
            _neighbors[_neighborCount].snrDb = (float)atof(entry.substr(c2 + 1, c3 - c2 - 1).c_str());
            _neighbors[_neighborCount].lastSeenMs = (uint32_t)strtoul(entry.substr(c3 + 1).c_str(), nullptr, 10);
            ++_neighborCount;
            start = sep + 1;
        }
    }
    std::string gps(_prefs->getString(KEY_GPS, "").c_str());
    if (!gps.empty()) {
        double lat = 0, lon = 0;
        unsigned fix = 0;
        unsigned long t = 0;
        if (sscanf(gps.c_str(), "%lf,%lf,%u,%lu", &lat, &lon, &fix, &t) == 4) {
            _lastContact.lastGpsFixMs = (uint32_t)t;
        }
    }
    _lastContact.lastTxMs = _prefs->getUInt(KEY_TX, 0);
    _lastContact.lastRxMs = _prefs->getUInt(KEY_RX, 0);
    _lastContact.lastGpsFixMs = _prefs->getUInt(KEY_GPS_TIME, _lastContact.lastGpsFixMs);
}

} // namespace ap
