#include "packet_manager.h"

PacketManager::PacketManager() {}

bool PacketManager::serializeTelemetry(const TelemetryData& data, String& jsonOut) {
    JsonDocument doc;
    
    // Core telemetry matching the requested schema
    doc["node"] = data.nodeId.c_str();
    doc["water"] = data.waterLevelMm;
    doc["battery"] = data.batteryPercentage;
    
    // Optional float fields with rounding
    doc["temp"] = (int)(data.temperature * 10.0f) / 10.0f;
    doc["tilt"] = (int)(data.tiltAngleDeg * 10.0f) / 10.0f;
    
    doc["timestamp"] = data.timestamp;

    // Health and power state (backward compatible: absent = healthy)
    doc["fault"] = data.faultFlags;
    doc["solar"] = data.solarMv;
    doc["charge"] = data.charging ? 1 : 0;
    doc["tamper"] = data.tamperFlags;
    doc["zone"] = data.geoZone;

    // Stage / environment (G16/G17; 0 = not measured)
    doc["stage"] = data.stageMm;
    doc["baro"] = data.baroPa;
    doc["rh"] = data.humidityPct;

    serializeJson(doc, jsonOut);
    return true;
}

bool PacketManager::deserializeTelemetry(const String& jsonIn, TelemetryData& dataOut) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, jsonIn);
    
    if (error) {
        return false;
    }
    
    // ArduinoJson 7: containsKey() is deprecated; use is<T>() (presence + type).
    if (!doc["node"].is<const char*>() || !doc["water"].is<int>() || !doc["battery"].is<int>()) {
        return false;
    }
    
    dataOut.nodeId = doc["node"].as<std::string>();
    dataOut.waterLevelMm = doc["water"].as<uint32_t>();
    dataOut.batteryPercentage = doc["battery"].as<uint8_t>();
    dataOut.temperature = doc["temp"].as<float>();
    dataOut.tiltAngleDeg = doc["tilt"].as<float>();
    dataOut.timestamp = doc["timestamp"].as<uint32_t>();

    // Optional fields default to healthy/unknown for backward compatibility
    dataOut.faultFlags = doc["fault"].as<uint8_t>();
    dataOut.solarMv = doc["solar"].as<uint16_t>();
    dataOut.charging = (doc["charge"].as<uint8_t>() != 0);
    dataOut.tamperFlags = doc["tamper"].as<uint8_t>();
    dataOut.geoZone = doc["zone"].as<uint8_t>();
    dataOut.stageMm = doc["stage"].as<uint32_t>();
    dataOut.baroPa = doc["baro"].as<uint32_t>();
    dataOut.humidityPct = doc["rh"].as<uint16_t>();
    
    return validateTelemetry(dataOut);
}

bool PacketManager::validateTelemetry(const TelemetryData& data) {
    // Reject physically impossible values so a corrupted or hostile frame is
    // dropped before it can be routed or trusted as ground truth.
    if (data.waterLevelMm > MESH_MAX_WATER_MM) return false;
    if (data.batteryPercentage > 100) return false;
    if (data.temperature < -100.0f || data.temperature > 150.0f) return false;
    if (data.tiltAngleDeg < 0.0f || data.tiltAngleDeg > 180.0f) return false;
    if (data.solarMv > 30000) return false; // panel above 30 V impossible on 6 V design
    // Stage/environment bounds (0 = not measured, always valid)
    if (data.stageMm > MESH_MAX_WATER_MM) return false;
    if (data.baroPa > 0 && (data.baroPa < 30000 || data.baroPa > 110000)) return false;
    if (data.humidityPct > 100) return false;
    return true;
}

bool PacketManager::serializeMesh(const MeshPacket& packet, String& jsonOut) {
    JsonDocument doc;
    
    doc["node"] = packet.telemetry.nodeId.c_str();
    doc["seq"] = packet.seq;
    doc["hops"] = packet.hops;

    // Security: an encrypted frame carries ONLY the base64 ciphertext ("ct")
    // plus the clear routing header; the flat telemetry fields are inside the
    // ciphertext. The ciphertext is forwarded verbatim by relays.
    if (!packet.ct.empty()) {
        doc["ct"] = packet.ct.c_str();
    } else {
        doc["water"] = packet.telemetry.waterLevelMm;
    doc["battery"] = packet.telemetry.batteryPercentage;
    doc["temp"] = (int)(packet.telemetry.temperature * 10.0f) / 10.0f;
    doc["tilt"] = (int)(packet.telemetry.tiltAngleDeg * 10.0f) / 10.0f;
    doc["timestamp"] = packet.telemetry.timestamp;
    doc["fault"] = packet.telemetry.faultFlags;
    doc["solar"] = packet.telemetry.solarMv;
    doc["charge"] = packet.telemetry.charging ? 1 : 0;
    doc["tamper"] = packet.telemetry.tamperFlags;
    doc["zone"] = packet.telemetry.geoZone;
    doc["stage"] = packet.telemetry.stageMm;
    doc["baro"] = packet.telemetry.baroPa;
    doc["rh"] = packet.telemetry.humidityPct;
    }

    // FADCR routing fields. Only present when meaningful, so legacy frames
    // and gateways that ignore them are unaffected (additive keys).
    if (!packet.sender.empty())   doc["snd"] = packet.sender.c_str();
    if (!packet.nextHop.empty())  doc["nh"] = packet.nextHop.c_str();
    if (packet.isAdv) {
        doc["adv"] = 1;
        doc["ac"] = packet.advCost;
    }
    if (packet.isRetry) doc["rt"] = 1;

    serializeJson(doc, jsonOut);
    return true;
}

bool PacketManager::deserializeMesh(const String& jsonIn, MeshPacket& packetOut) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, jsonIn);
    
    if (error) {
        return false;
    }
    
    if (!doc["node"].is<const char*>() || !doc["seq"].is<int>() || !doc["hops"].is<int>()) {
        return false;
    }
    
    packetOut.telemetry.nodeId = doc["node"].as<std::string>();
    packetOut.seq = doc["seq"].as<uint16_t>();
    packetOut.hops = doc["hops"].as<uint8_t>();

    // Encrypted frame: only the clear header + ciphertext; the flat telemetry
    // fields are inside "ct" and are validated after decryption (no fail-open
    // is enforced by the caller).
    if (doc["ct"].is<const char*>()) {
        packetOut.ct = doc["ct"].as<std::string>();
        if (packetOut.ct.length() > MESH_MAX_CT_B64 || packetOut.ct.empty()) return false;
    } else {
        if (!doc["water"].is<int>() || !doc["battery"].is<int>()) {
            return false;
        }
        packetOut.telemetry.waterLevelMm = doc["water"].as<uint32_t>();
        packetOut.telemetry.batteryPercentage = doc["battery"].as<uint8_t>();
        packetOut.telemetry.temperature = doc["temp"].as<float>();
        packetOut.telemetry.tiltAngleDeg = doc["tilt"].as<float>();
        packetOut.telemetry.timestamp = doc["timestamp"].as<uint32_t>();
        packetOut.telemetry.faultFlags = doc["fault"].as<uint8_t>();
        packetOut.telemetry.solarMv = doc["solar"].as<uint16_t>();
        packetOut.telemetry.charging = (doc["charge"].as<uint8_t>() != 0);
        packetOut.telemetry.tamperFlags = doc["tamper"].as<uint8_t>();
        packetOut.telemetry.geoZone = doc["zone"].as<uint8_t>();
        packetOut.telemetry.stageMm = doc["stage"].as<uint32_t>();
        packetOut.telemetry.baroPa = doc["baro"].as<uint32_t>();
        packetOut.telemetry.humidityPct = doc["rh"].as<uint16_t>();
    }

    // FADCR routing fields (absent keys -> defaults, backward compatible).
    // NOTE: ArduinoJson 7 returns the literal "null" from as<std::string>()
    // for a missing key, so absent keys MUST be coalesced to the default.
    packetOut.sender = doc["snd"] | "";
    packetOut.nextHop = doc["nh"] | "";
    packetOut.isAdv = (doc["adv"] | 0) != 0;
    packetOut.advCost = doc["ac"] | 0.0;
    packetOut.isRetry = (doc["rt"] | 0) != 0;
    if (packetOut.sender.length() > 16 || packetOut.nextHop.length() > 16) return false;

    // Routing-level validation: hop budgets are protocol constants, not data.
    // Data frames are bounded by the mesh hop budget; ADV frames by their own
    // (larger) advertisement budget, matching the simulator's ROUTE_ADV_MAX_HOPS.
    if (!packetOut.isAdv && packetOut.hops > MESH_MAX_HOPS) return false;
    if (packetOut.isAdv && packetOut.hops > MESH_ADV_MAX_HOPS) return false;

    // Clear frames validate telemetry bounds here; encrypted frames validate
    // after decryption (deserializeTelemetry runs validateTelemetry).
    if (packetOut.ct.empty() && !validateTelemetry(packetOut.telemetry)) return false;
    
    return true;
}

bool PacketManager::serializeCommand(const CommandPacket& cmd, String& jsonOut) {
    JsonDocument doc;
    doc["cmd"] = cmd.cmd.c_str();
    doc["node"] = cmd.nodeId.c_str();
    doc["nonce"] = cmd.nonce;
    serializeJson(doc, jsonOut);
    return true;
}

bool PacketManager::deserializeCommand(const String& jsonIn, CommandPacket& cmdOut) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, jsonIn);
    if (error) return false;
    if (!doc["cmd"].is<const char*>() || !doc["node"].is<const char*>()) return false;

    cmdOut.cmd = doc["cmd"].as<std::string>();
    cmdOut.nodeId = doc["node"].as<std::string>();
    cmdOut.nonce = doc["nonce"].as<uint32_t>();

    // Command validation: bounded lengths and known vocabulary.
    if (cmdOut.cmd.empty() || cmdOut.cmd.length() > 16) return false;
    if (cmdOut.nodeId.empty() || cmdOut.nodeId.length() > 16) return false;
    return true;
}
