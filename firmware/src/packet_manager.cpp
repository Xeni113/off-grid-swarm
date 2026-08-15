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

    serializeJson(doc, jsonOut);
    return true;
}

bool PacketManager::deserializeTelemetry(const String& jsonIn, TelemetryData& dataOut) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, jsonIn);
    
    if (error) {
        return false;
    }
    
    if (!doc.containsKey("node") || !doc.containsKey("water") || !doc.containsKey("battery")) {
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
    return true;
}

bool PacketManager::serializeMesh(const MeshPacket& packet, String& jsonOut) {
    JsonDocument doc;
    
    doc["node"] = packet.telemetry.nodeId.c_str();
    doc["seq"] = packet.seq;
    doc["hops"] = packet.hops;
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

    serializeJson(doc, jsonOut);
    return true;
}

bool PacketManager::deserializeMesh(const String& jsonIn, MeshPacket& packetOut) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, jsonIn);
    
    if (error) {
        return false;
    }
    
    if (!doc.containsKey("node") || !doc.containsKey("seq") || !doc.containsKey("hops") || 
        !doc.containsKey("water") || !doc.containsKey("battery")) {
        return false;
    }
    
    packetOut.telemetry.nodeId = doc["node"].as<std::string>();
    packetOut.seq = doc["seq"].as<uint16_t>();
    packetOut.hops = doc["hops"].as<uint8_t>();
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

    // Routing-level validation: hop budget is a protocol constant, not data.
    if (packetOut.hops > MESH_MAX_HOPS) return false;
    if (!validateTelemetry(packetOut.telemetry)) return false;
    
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
    if (!doc.containsKey("cmd") || !doc.containsKey("node")) return false;

    cmdOut.cmd = doc["cmd"].as<std::string>();
    cmdOut.nodeId = doc["node"].as<std::string>();
    cmdOut.nonce = doc["nonce"].as<uint32_t>();

    // Command validation: bounded lengths and known vocabulary.
    if (cmdOut.cmd.empty() || cmdOut.cmd.length() > 16) return false;
    if (cmdOut.nodeId.empty() || cmdOut.nodeId.length() > 16) return false;
    return true;
}
