#pragma once
#include <Arduino.h>
#include <stdint.h>
#include <string.h>

static constexpr uint8_t SWARM_MAGIC        = 0xB7;
static constexpr uint8_t SWARM_PROTO_VER    = 1;
static constexpr uint8_t PKT_TYPE_TELEMETRY = 0x01;

enum AlertLevel : uint8_t {
    ALERT_NORMAL       = 0,
    ALERT_WARNING      = 1,
    ALERT_CRITICAL     = 2,
    ALERT_SENSOR_ERROR = 3
};

struct __attribute__((packed)) SwarmPacket {
    uint8_t  magic;
    uint8_t  version;
    uint8_t  pkt_type;
    uint8_t  src_id;
    uint8_t  last_hop_id;
    uint8_t  hop_count;
    uint8_t  ttl;
    uint8_t  alert_level;
    uint32_t seq;
    uint16_t fault_mask;
    uint16_t vbat_mv;
    int16_t  dist_mm;
    int16_t  stage_mm;
    int16_t  rate_mm_min;
    int16_t  temp_c_x10;
    uint16_t press_pa_div10;
    uint16_t tilt_deg_x10;
    uint16_t motion_mg;
    int32_t  lat_e7;
    int32_t  lon_e7;
    uint8_t  sats;
    uint8_t  gps_valid;
    uint16_t crc16;
};

static_assert(sizeof(SwarmPacket) == 42, "SwarmPacket unexpected size");

inline uint16_t computeCrc16(const uint8_t *data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint16_t>(data[i]) << 8;
        for (uint8_t b = 0; b < 8; ++b) {
            crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) : (crc << 1);
        }
    }
    return crc;
}

inline void finalizePacket(SwarmPacket &pkt) {
    pkt.crc16 = computeCrc16(reinterpret_cast<const uint8_t *>(&pkt),
                             sizeof(SwarmPacket) - sizeof(pkt.crc16));
}

inline bool validatePacket(const SwarmPacket &pkt) {
    if (pkt.magic != SWARM_MAGIC || pkt.version != SWARM_PROTO_VER) {
        return false;
    }
    uint16_t expected = computeCrc16(reinterpret_cast<const uint8_t *>(&pkt),
                                     sizeof(SwarmPacket) - sizeof(pkt.crc16));
    return expected == pkt.crc16;
}

class SeenCache {
public:
    static constexpr size_t CAPACITY = 48;

    bool hasSeen(uint8_t srcId, uint32_t seq) const {
        for (size_t i = 0; i < CAPACITY; ++i) {
            if (entries_[i].valid && entries_[i].srcId == srcId && entries_[i].seq == seq) {
                return true;
            }
        }
        return false;
    }

    void markSeen(uint8_t srcId, uint32_t seq) {
        if (hasSeen(srcId, seq)) return;
        entries_[cursor_] = {srcId, seq, true};
        cursor_ = (cursor_ + 1) % CAPACITY;
    }

private:
    struct Entry {
        uint8_t  srcId = 0;
        uint32_t seq   = 0;
        bool     valid = false;
    };
    Entry  entries_[CAPACITY]{};
    size_t cursor_ = 0;
};