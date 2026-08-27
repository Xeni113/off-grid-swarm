#ifndef PACKET_MANAGER_H
#define PACKET_MANAGER_H

#include "hal_interface.h"

#if defined(TARGET_ESP32)
#include <Arduino.h>
#else
#include "mocks/Arduino.h"
#endif

#include <ArduinoJson.h>
#include <string>

// ---------------------------------------------------------------------------
// Fault flags (bitmask, 0 = healthy). Serialized as "fault" in JSON payloads
// so a gateway can distinguish "no flood" from "sensor dead".
// ---------------------------------------------------------------------------
constexpr uint8_t FAULT_SENSOR      = 0x01; // ultrasonic acquisition failure
constexpr uint8_t FAULT_IMU         = 0x02; // IMU init/acquisition failure
constexpr uint8_t FAULT_RADIO       = 0x04; // radio init or TX failure
constexpr uint8_t FAULT_LOW_BATTERY = 0x08; // energy at/under CRITICAL
constexpr uint8_t FAULT_TAMPER      = 0x10; // tamper latch active (asset protection)
constexpr uint8_t FAULT_GEOFENCE    = 0x20; // geofence breach latched
constexpr uint8_t FAULT_PROBE       = 0x40; // MS5837 probe init/acquisition failure (G16)
constexpr uint8_t FAULT_BARO        = 0x80; // BME280 init/acquisition failure (G17)

// Packet validation bounds (reject malformed/out-of-range frames before routing)
constexpr uint16_t MESH_MAX_HOPS = 5;            // flood hop budget: matches firmware runtime, simulator MAX_HOPS=5, docs/architecture.md.
// NOTE: docs/MESH_PROTOCOL.md (target design) specifies hop_limit 1..8; raising this
// requires a coordinated firmware+simulator change and field evidence (see CONTRADICTION_REPORT C1).
constexpr uint8_t MESH_ADV_MAX_HOPS = 8;         // FADCR route-ADV propagation budget (sim ROUTE_ADV_MAX_HOPS=8)
constexpr uint32_t MESH_MAX_WATER_MM = 100000;   // 100 m stage, physical bound
constexpr int16_t  MESH_MIN_TEMP_CDEG = -4000;   // -40.00 C
constexpr int16_t  MESH_MAX_TEMP_CDEG = 15000;   // +150.00 C
constexpr uint16_t MESH_MAX_TILT_CDEG = 18000;   // 180.00 degrees

// Security layer (mesh_security.h): base64 ciphertext||tag bound for the "ct"
// field on encrypted data frames (inner payload <= 256 B + 16 B tag).
constexpr size_t MESH_MAX_CT_B64 = 512;

struct TelemetryData {
    // All fields default-initialized: an unset struct must never serialize
    // garbage that then fails plausibility validation.
    std::string nodeId;
    uint32_t waterLevelMm = 0;
    uint8_t batteryPercentage = 0;
    float temperature = 0.0f;
    float tiltAngleDeg = 0.0f;
    uint32_t timestamp = 0;
    uint8_t faultFlags = 0;   // bitmask of FAULT_* flags
    uint16_t solarMv = 0;     // solar panel voltage in mV (0 = not sampled)
    bool charging = false;    // solar input > battery + diode drop
    uint8_t tamperFlags = 0;  // ap::TamperManager flags (0 = secure)
    uint8_t geoZone = 0;      // ap::GeofenceManager zone (0 inside, 1 breach, 2 unknown)
    uint32_t stageMm = 0;     // absolute stage above install datum (mm); 0 = not measured (G16)
    uint32_t baroPa = 0;      // atmospheric pressure (Pa); 0 = not measured (G17)
    uint16_t humidityPct = 0; // cabin relative humidity (%); 0 = not measured (G17)
};

// Lightweight mesh command frame for asset-protection control
// (e.g. {"cmd":"RECOVER","node":"BB01","nonce":42}).
struct CommandPacket {
    std::string cmd;    // e.g. "RECOVER", "REARM", "BEACON_OFF"
    std::string nodeId; // target node ("*" = all)
    uint32_t nonce = 0; // anti-replay aid; monotonically increasing per sender
};

struct MeshPacket {
    uint16_t seq;
    uint8_t hops;
    TelemetryData telemetry;

    // FADCR routing fields (firmware FADCR port; see docs/FADCR_TRACEABILITY.md).
    // Legacy frames without these keys deserialize to the defaults below, so
    // the wire format stays backward compatible (flood semantics).
    std::string sender;    // immediate forwarder; "" = unset (legacy/local origin)
    std::string nextHop;   // intended forwarder; "" = unstamped, "FLOOD" = explicit flood fallback
    bool isAdv = false;    // FADCR route advertisement frame
    double advCost = 0.0;  // accumulated route cost (ADV frames only)
    bool isRetry = false;  // failover retry: keep the fixed next hop (sim is_retry)

    // Mesh security (docs/MESH_SECURITY_REPORT.md). Non-empty = the telemetry
    // payload rides as base64 ChaCha20-Poly1305 ciphertext||tag in "ct" and the
    // flat telemetry fields are absent from the wire frame. The ciphertext is
    // origin-stamped and travels unmodified through relays (re-serialization
    // preserves it verbatim). Empty = legacy clear frame.
    std::string ct;
};

class PacketManager {
public:
    PacketManager();

    // Create the required JSON telemetry string: {"node":"BB01","water":145,"battery":82,"timestamp":123456}
    // Note: We also append temp and tilt for completeness, but keep the core schema intact.
    static bool serializeTelemetry(const TelemetryData& data, String& jsonOut);
    
    // Parse a JSON telemetry string back into the struct
    static bool deserializeTelemetry(const String& jsonIn, TelemetryData& dataOut);

    // Create a mesh-encapsulated JSON packet adding routing parameters: seq and hops
    static bool serializeMesh(const MeshPacket& packet, String& jsonOut);

    // Parse a mesh-encapsulated JSON packet. Encrypted frames ("ct" present)
    // parse the clear routing header and stash the ciphertext in packet.ct;
    // the caller must open it via MeshSecurityManager before trusting
    // telemetry (no fail-open at the routing layer).
    static bool deserializeMesh(const String& jsonIn, MeshPacket& packetOut);

    // Validate telemetry plausibility bounds (shared by both deserializers)
    static bool validateTelemetry(const TelemetryData& data);

    // Mesh command frames (asset-protection control: RECOVER / REARM / ...)
    static bool serializeCommand(const CommandPacket& cmd, String& jsonOut);
    static bool deserializeCommand(const String& jsonIn, CommandPacket& cmdOut);
};

#endif // PACKET_MANAGER_H
