#ifndef ASSET_PROTECTION_NODE_RECOVERY_DATABASE_H
#define ASSET_PROTECTION_NODE_RECOVERY_DATABASE_H

#include "asset_protection/geo_types.h"
#include "asset_protection/nmea_parser.h"

#include <cstdint>
#include <string>

// ---------------------------------------------------------------------------
// Last-seen tracking for search-and-recovery operations.
//
// Bounded RAM tables (no heap, fixed sizes):
//   - neighbor history: last RSSI/SNR per origin, with last-seen time
//   - GPS snapshots: ring of recent fixes (from the GPS, when fitted)
//   - last-contact record: own last TX, last RX, last GPS fix time
//
// Persistence is rate-limited to NVS ("asset_recov" namespace): recovery data
// must survive node death, but NVS writes must not wear flash (per
// POWER_MANAGEMENT.md, persistent writes are rate-limited).
// ---------------------------------------------------------------------------

class Preferences; // mock or ESP32 Preferences

namespace ap {

class NodeRecoveryDatabase {
public:
    static constexpr size_t MAX_NEIGHBORS = 16;
    static constexpr size_t MAX_GPS_SNAPSHOTS = 8;

    struct NeighborRecord {
        std::string origin;
        float rssiDbm = -120.0f;
        float snrDb = 0.0f;
        uint32_t lastSeenMs = 0;
        uint32_t count = 0;
    };

    struct GpsSnapshot {
        geo::Location location;
        gps::FixQuality fix = gps::FixQuality::NO_FIX;
        uint32_t timeMs = 0;
    };

    struct LastContact {
        uint32_t lastTxMs = 0;
        uint32_t lastRxMs = 0;
        uint32_t lastGpsFixMs = 0;
        uint32_t lastNeighborCount = 0;
    };

    NodeRecoveryDatabase();

    // Bind persistence (ESP32 Preferences or native mock). begin() must be
    // called before loadPersisted().
    bool begin();

    // Neighbor history
    void recordNeighbor(const std::string& origin, float rssiDbm, float snrDb,
                        uint32_t nowMs);
    bool getNeighbor(const std::string& origin, NeighborRecord& out) const;
    size_t neighborCount() const { return _neighborCount; }
    void getNeighborsSnapshot(NeighborRecord* out, size_t max) const;

    // GPS snapshots
    void recordGpsFix(const geo::Location& loc, gps::FixQuality fix, uint32_t nowMs);
    size_t gpsSnapshotCount() const { return _gpsCount; }

    // Last contact
    void noteTx(uint32_t nowMs) { _lastContact.lastTxMs = nowMs; }
    void noteRx(uint32_t nowMs) { _lastContact.lastRxMs = nowMs; }
    const LastContact& lastContact() const { return _lastContact; }

    // Persistence (rate-limited by the caller)
    void persist();
    void loadPersisted();

private:
    NeighborRecord _neighbors[MAX_NEIGHBORS];
    size_t _neighborCount = 0;
    GpsSnapshot _gps[MAX_GPS_SNAPSHOTS];
    size_t _gpsCount = 0;
    size_t _gpsHead = 0;
    LastContact _lastContact;

    Preferences* _prefs = nullptr;
    bool _persistDirty = false;
};

} // namespace ap

#endif // ASSET_PROTECTION_NODE_RECOVERY_DATABASE_H
