#ifndef LORA_MANAGER_H
#define LORA_MANAGER_H

#include "hal_interface.h"
#include "packet_manager.h"

#if defined(TARGET_ESP32)
#include <Arduino.h>
#include <RadioLib.h>
#else
#include "mocks/Arduino.h"
#include "mocks/RadioLib.h"
#endif

#include <string>
#include <vector>

struct SeenPacket {
    std::string nodeId;
    uint16_t seq;
};

class LoRaManager {
private:
    SX1262* _radio;
    bool _initialized = false;

    // Maximum accepted frame length (JSON mesh payloads are < 300 B).
    static constexpr size_t MAX_PACKET_LEN = 512;
    
    // Duplicate packet deduplication buffer
    static constexpr size_t SEEN_BUFFER_SIZE = 32;
    SeenPacket _seenPackets[SEEN_BUFFER_SIZE];
    size_t _seenIndex = 0;
    
    uint16_t _localSeqNum = 0;
    
    // Add packet to duplicate cache
    void addToSeenCache(const std::string& nodeId, uint16_t seq);
    
    // Check if packet was already handled
    bool isDuplicate(const std::string& nodeId, uint16_t seq);

public:
    LoRaManager();
    ~LoRaManager();

    // Initialize SPI and the SX1262 LoRa module
    bool begin(float freq, float bw, uint8_t sf, uint8_t cr, uint8_t sync, int8_t power);

    // Transmit a raw string payload over LoRa
    bool transmitRaw(const String& payload);

    // Formats and sends a local node's telemetry as a new Mesh Packet (seq incremented)
    bool sendTelemetryMesh(const TelemetryData& telemetry);

    // Poll for incoming packet, returns true if a packet was read
    bool pollReceive(String& payloadOut, float& rssiOut, float& snrOut);

    // Process mesh routing for incoming packets
    // If packet needs forwarding, returns true and populates forwardPayloadOut
    bool processMeshRouting(const String& incomingPayload, String& forwardPayloadOut, TelemetryData& extractedTelemetryOut);

    // Helper for debugging/testing
    void injectTestPacket(const std::string& testPayload);
};

#endif // LORA_MANAGER_H
