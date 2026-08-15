#include "lora_manager.h"

LoRaManager::LoRaManager() {
    // Instantiate RadioLib module
    Module* mod = new Module(HAL::LORA_NSS, HAL::LORA_DIO1, HAL::LORA_RESET, HAL::LORA_BUSY);
    _radio = new SX1262(mod);
    
    // Clear seen packet list
    for (size_t i = 0; i < SEEN_BUFFER_SIZE; ++i) {
        _seenPackets[i].nodeId = "";
        _seenPackets[i].seq = 0;
    }
}

LoRaManager::~LoRaManager() {
    delete _radio;
}

bool LoRaManager::begin(float freq, float bw, uint8_t sf, uint8_t cr, uint8_t sync, int8_t power) {
    int state = _radio->begin(freq, bw, sf, cr, sync, power);
    if (state == RADIOLIB_ERR_NONE) {
        _initialized = true;
        _radio->startReceive();
        Serial.println("[LoRaManager] SX1262 LoRa module initialized and listening.");
        return true;
    } else {
        Serial.print("[LoRaManager] ERROR: Failed to initialize SX1262, code: ");
        Serial.println(state);
        return false;
    }
}

bool LoRaManager::transmitRaw(const String& payload) {
    if (!_initialized) return false;
    
    // SX1262 block transmission (RadioLib halts listening during transmit)
    int state = _radio->transmit(payload.c_str());
    
    // Re-enable receive mode
    _radio->startReceive();
    
    return (state == RADIOLIB_ERR_NONE);
}

bool LoRaManager::sendTelemetryMesh(const TelemetryData& telemetry) {
    _localSeqNum++;
    
    MeshPacket packet;
    packet.seq = _localSeqNum;
    packet.hops = 0;
    packet.telemetry = telemetry;
    
    // Mark our own packet in the seen cache to prevent rebroadcasting
    addToSeenCache(telemetry.nodeId, _localSeqNum);

    String payload;
    if (PacketManager::serializeMesh(packet, payload)) {
        Serial.print("[LoRaManager] Broadcasting Mesh Packet: ");
        Serial.println(payload);
        return transmitRaw(payload);
    }
    return false;
}

bool LoRaManager::pollReceive(String& payloadOut, float& rssiOut, float& snrOut) {
    if (!_initialized) return false;

    size_t length = _radio->getPacketLength();
    // Guard: a corrupted length field must never drive an oversized read.
    if (length == 0 || length > MAX_PACKET_LEN) {
        _radio->startReceive(); // re-arm RX after discarding the bad frame
        return false;
    }

    // Fixed stack buffer: no heap churn on the receive hot path.
    uint8_t buffer[MAX_PACKET_LEN + 1];
    int state = _radio->readData(buffer, length);
    buffer[length] = '\0';
    
    if (state == RADIOLIB_ERR_NONE) {
        payloadOut = (char*)buffer;
        rssiOut = _radio->getRSSI();
        snrOut = _radio->getSNR();
        
        // Restart receiver mode
        _radio->startReceive();
        return true;
    }
    _radio->startReceive();
    return false;
}

bool LoRaManager::processMeshRouting(const String& incomingPayload, String& forwardPayloadOut, TelemetryData& extractedTelemetryOut) {
    MeshPacket packet;
    if (!PacketManager::deserializeMesh(incomingPayload, packet)) {
        // Not a valid mesh packet, ignore
        return false;
    }

    extractedTelemetryOut = packet.telemetry;

    // Deduplication check
    if (isDuplicate(packet.telemetry.nodeId, packet.seq)) {
        return false; // Packet already processed, discard
    }

    // Add to seen cache
    addToSeenCache(packet.telemetry.nodeId, packet.seq);

    // Hops calculation (routing threshold limit to prevent infinite loops)
    if (packet.hops >= 5) {
        Serial.print("[LoRaManager] Discarding packet from ");
        Serial.print(packet.telemetry.nodeId.c_str());
        Serial.println(" - Max hop count exceeded (>= 5).");
        return false;
    }

    // Increment hops and serialize for forward transmission
    packet.hops++;
    
    if (PacketManager::serializeMesh(packet, forwardPayloadOut)) {
        return true;
    }
    
    return false;
}

bool LoRaManager::isDuplicate(const std::string& nodeId, uint16_t seq) {
    for (size_t i = 0; i < SEEN_BUFFER_SIZE; ++i) {
        if (_seenPackets[i].nodeId == nodeId && _seenPackets[i].seq == seq) {
            return true;
        }
    }
    return false;
}

void LoRaManager::addToSeenCache(const std::string& nodeId, uint16_t seq) {
    _seenPackets[_seenIndex].nodeId = nodeId;
    _seenPackets[_seenIndex].seq = seq;
    _seenIndex = (_seenIndex + 1) % SEEN_BUFFER_SIZE;
}

void LoRaManager::injectTestPacket(const std::string& testPayload) {
#if !defined(TARGET_ESP32)
    _radio->mockInjectReceivedPacket(testPayload);
#else
    (void)testPayload;
#endif
}
