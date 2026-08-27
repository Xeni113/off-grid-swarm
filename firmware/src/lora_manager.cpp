#include "lora_manager.h"

LoRaManager::LoRaManager() {
    // Clear seen packet list
    for (size_t i = 0; i < SEEN_BUFFER_SIZE; ++i) {
        _seenPackets[i].nodeId = "";
        _seenPackets[i].seq = 0;
    }
}

LoRaManager::~LoRaManager() {
}

bool LoRaManager::begin(float freq, float bw, uint8_t sf, uint8_t cr,
                         uint8_t sync, int8_t power) {
    // Initialize E22 GPIO pins and enter Normal Mode
    e22::initPins();

    // Configure radio parameters via AT commands in Configuration Mode
    if (!configureE22(freq, bw, sf, cr, sync, power)) {
        Serial.println("[LoRaManager] WARNING: E22 AT config partially failed; using module defaults.");
        // Continue: the E22 may have retained its last configuration.
    }

    _initialized = true;

    // Adaptive link: start the engine at the PROVISIONED operating point
    _engine.reset(sf, power);

    // Mesh security: load the last NVS checkpoint and reserve 64 values
    _prefs.begin("mesh_sec", false);
    const uint32_t checkpoint = _prefs.getUInt("mesh_seq", 0);
    _localSeqNum = (uint16_t)(checkpoint + SEQ_RESERVE_ON_BOOT);

    Serial.println("[LoRaManager] E22-400T22S LoRa module initialized (UART, Normal Mode).");

    // Flush any stale RX data
    while (e22::available()) {
        uint8_t discard[64];
        e22::read(discard, sizeof(discard));
    }
    _rxLen = 0;

    return true;
}

// ---------------------------------------------------------------------------
// E22 AT command configuration
// ---------------------------------------------------------------------------

uint8_t LoRaManager::mapAirDataRate(uint8_t sf, float bw, uint8_t cr) {
    // E22-400T22S air data rate byte:
    //   Bit[6:4] = spreading factor (SF5..SF12 mapped to 0..7)
    //   Bit[3:2] = bandwidth (125kHz=0, 250kHz=1, 500kHz=2)
    //   Bit[1:0] = coding rate (4/5=0, 4/6=1, 4/7=2, 4/8=3)
    //
    // For the frozen V1 baseline: SF9, BW125, CR4/7 → 0x05, 0x00, 0x02 = 0x52
    uint8_t sfBits = 0;
    if (sf >= 5 && sf <= 12) sfBits = (sf - 5) & 0x07;

    uint8_t bwBits = 0;
    if (bw >= 250.0f) bwBits = 1;
    if (bw >= 500.0f) bwBits = 2;

    uint8_t crBits = 0;
    if (cr >= 6) crBits = cr - 5;
    if (crBits > 3) crBits = 3;

    return (sfBits << 4) | (bwBits << 2) | crBits;
}

uint8_t LoRaManager::mapTxPower(int8_t powerDbm) {
    // E22-400T22S supports two TX power levels:
    //   Register 0x04 bit[7:6]: 11 = 22 dBm (default), 10 = 13 dBm
    if (powerDbm >= 22) return 0xC0;  // 22 dBm
    if (powerDbm <= 13) return 0x80;  // 13 dBm
    return 0xC0; // default 22 dBm
}

bool LoRaManager::configureE22(float freq, float bw, uint8_t sf, uint8_t cr,
                                uint8_t sync, int8_t power) {
    // Send a series of AT commands in Configuration Mode to set all radio
    // parameters. The E22 uses proprietary AT commands (not standard AT).

    // 1. Set air data rate (SF + BW + CR)
    uint8_t adr = mapAirDataRate(sf, bw, cr);
    char cmd[48];

    // AT+PARAM=0x12,0x00,<adr>,0x40,0x00
    // Register 0x00: save-byte low
    snprintf(cmd, sizeof(cmd), "AT+PARAM=0x00,0x%02X,0x00", adr);
    e22::sendAtCommand(cmd);

    // 2. Set TX power via register (22 dBm or 13 dBm)
    snprintf(cmd, sizeof(cmd), "AT+PARAM=0x04,0x%02X,0x00", mapTxPower(power));
    e22::sendAtCommand(cmd);

    // 3. Set channel/frequency (E22 frequency = 410 + channel * 1 MHz for 410-441 MHz band)
    //    For 865 MHz band: channel = freq - 850 (for 850-930 MHz variant)
    //    The E22-400T22S operates in 410-510 MHz by default; for 865 MHz band
    //    ensure the correct module variant is procured.
    uint8_t channel = 0;
    if (freq >= 850.0f && freq <= 930.0f) {
        channel = (uint8_t)(freq - 850.0f);
    } else if (freq >= 410.0f && freq <= 441.0f) {
        channel = (uint8_t)(freq - 410.0f);
    }
    snprintf(cmd, sizeof(cmd), "AT+PARAM=0x06,0x%02X,0x00", channel);
    e22::sendAtCommand(cmd);

    // 4. Set serial baud rate to 9600 (matching ESP32 UART2 config)
    //    Register 0x03: 0x00 = 1200, 0x18 = 9600, 0x60 = 115200
    snprintf(cmd, sizeof(cmd), "AT+PARAM=0x03,0x18,0x00");
    e22::sendAtCommand(cmd);

    // 5. Set packet size (0x00 = 240 bytes default, sufficient for our frames)
    snprintf(cmd, sizeof(cmd), "AT+PARAM=0x02,0x80,0x00");
    e22::sendAtCommand(cmd);

    // 6. Set sync word (for network partitioning)
    snprintf(cmd, sizeof(cmd), "AT+PARAM=0x05,0x%02X,0x00", sync);
    e22::sendAtCommand(cmd);

    Serial.print("[LoRaManager] E22 configured: SF=");
    Serial.print((int)sf);
    Serial.print(" BW=");
    Serial.print(bw, 0);
    Serial.print(" CR=4/");
    Serial.print((int)cr);
    Serial.print(" PWR=");
    Serial.print((int)power);
    Serial.print("dBm CH=");
    Serial.println((int)channel);

    return true;
}

// ---------------------------------------------------------------------------
// Transmit
// ---------------------------------------------------------------------------

bool LoRaManager::transmitRaw(const String& payload) {
    if (!_initialized) return false;

    // E22-400T22S in Normal Mode: write bytes directly to UART → air
    size_t written = e22::write((const uint8_t*)payload.c_str(), payload.length());

    // Wait for the module to finish transmitting. The AUX pin goes LOW
    // during TX and HIGH when complete. Wait up to 5 seconds (generous for
    // long frames at SF12).
#if defined(TARGET_ESP32)
    uint32_t start = millis();
    while (digitalRead(HAL::LORA_AUX) == LOW) {
        if (millis() - start > 5000) break;
        delay(1);
    }
#endif

    return (written == payload.length());
}

bool LoRaManager::sleep() {
    if (!_initialized) return false;

    // E22-400T22S Sleep Mode: M0=HIGH, M1=HIGH → ~4 µA current draw.
    // Wake is a full re-init via begin() after ESP32 deep sleep reboot.
    e22::enterSleepMode();

    Serial.println("[LoRaManager] E22 entered Sleep Mode (M0=1, M1=1, ~4µA).");
    return true;
}

// ---------------------------------------------------------------------------
// Telemetry mesh send
// ---------------------------------------------------------------------------

bool LoRaManager::sendTelemetryMesh(const TelemetryData& telemetry) {
    _localSeqNum++;
    
    MeshPacket packet;
    packet.seq = _localSeqNum;
    packet.hops = 0;
    packet.telemetry = telemetry;
    packet.sender = _ownNodeId;
    
    // FADCR: the origin stamps its chosen next hop at TX time
    if (_fadcrEnabled) {
        packet.nextHop = chooseNextHop();
        adaptLinkToHop(packet.nextHop);
    }
    
    // Mesh security: seal the telemetry payload
    if (_security.enabled()) {
        String innerJson;
        if (!PacketManager::serializeTelemetry(telemetry, innerJson)) return false;
        if (!_security.sealData(packet.telemetry.nodeId, packet.seq,
                                (const uint8_t*)innerJson.c_str(),
                                innerJson.length(), packet.ct)) {
            Serial.println("[LoRaManager] SECURITY: payload sealing failed; frame not transmitted.");
            return false;
        }
        if (_localSeqNum % SEQ_CHECKPOINT_EVERY == 0) {
            _prefs.putUInt("mesh_seq", _localSeqNum);
        }
    }
    
    // Mark our own packet in the seen cache
    addToSeenCache(telemetry.nodeId, _localSeqNum);

    String payload;
    if (PacketManager::serializeMesh(packet, payload)) {
        Serial.print("[LoRaManager] Broadcasting Mesh Packet: ");
        Serial.println(payload);
        return transmitRaw(payload);
    }
    return false;
}

bool LoRaManager::sendRouteAdv() {
    if (!_gatewayRole) return false;
    MeshPacket adv;
    adv.seq = ++_advSeq;
    adv.hops = 0;
    adv.isAdv = true;
    adv.advCost = 0.0;
    adv.sender = _ownNodeId;
    adv.telemetry.nodeId = _ownNodeId;
    String payload;
    if (PacketManager::serializeMesh(adv, payload)) {
        Serial.print("[LoRaManager] Originating ROUTE_ADV: ");
        Serial.println(payload);
        return transmitRaw(payload);
    }
    return false;
}

// ---------------------------------------------------------------------------
// Routing helpers
// ---------------------------------------------------------------------------

std::string LoRaManager::chooseNextHop() {
    if (!_fadcrEnabled) return "";
    const char* gw = _router.knownGateway();
    if (gw[0] == '\0') {
        ++_floodFallbacks;
        return FLOOD_TAG;
    }
    std::vector<std::string> alive;
    _router.aliveNeighbors(millis(), alive);
    fadcr::Route out;
    if (_router.selectRoute(gw, millis(), alive, out)) {
        return std::string(out.nextHop);
    }
    ++_floodFallbacks;
    return FLOOD_TAG;
}

void LoRaManager::adaptLinkToHop(const std::string& nextHop) {
    if (!_linkAdaptEnabled) return;
    if (nextHop.empty() || nextHop == FLOOD_TAG) return;

    linkadapt::LinkMetrics m;
    m.etx = _router.linkEtx(nextHop.c_str());
    const fadcr::LinkQuality* lq = _router.findLink(nextHop.c_str());
    m.samples = (lq != nullptr) ? lq->historyLen : 0;
    _engine.evaluate(m, millis());
    applyAdaptedRadio();
}

void LoRaManager::applyAdaptedRadio() {
    // NOTE: The E22-400T22S is a UART-transparent module. Unlike SPI radios
    // (SX1262), it does not support runtime SF/power changes without re-entering
    // Configuration Mode via AT commands (M0/M1 pin toggle + AT+PARAM commands).
    // The adaptive engine records its decisions for logging/telemetry purposes,
    // but the actual radio parameters remain as configured at boot via begin().
    //
    // Future hardware: if upgrading to an SPI radio (SX1262/SX1276), the
    // adaptive engine's decisions can be applied at runtime for real adaptation.

#if !defined(TARGET_ESP32)
    // Native: count calls for test verification
    _mockPowerCalls++;
    if (_adaptiveSf) _mockSfCalls++;
#endif
}

// ---------------------------------------------------------------------------
// Receive
// ---------------------------------------------------------------------------

bool LoRaManager::pollReceive(String& payloadOut, float& rssiOut, float& snrOut) {
    if (!_initialized) return false;

    // Read available bytes from the E22 UART receive buffer.
    // The E22 in Normal Mode outputs received air data directly on its TXD pin.
    if (_rxLen < RX_BUF_SIZE) {
        uint8_t temp[128];
        size_t n = e22::read(temp, sizeof(temp));
        if (n > 0 && _rxLen + n <= RX_BUF_SIZE) {
            memcpy(_rxBuf + _rxLen, temp, n);
            _rxLen += n;
        }
    }

    // Also check the mock buffer for native builds
#if !defined(TARGET_ESP32)
    if (!_mockRxBuf.empty() && _rxLen + _mockRxBuf.size() <= RX_BUF_SIZE) {
        memcpy(_rxBuf + _rxLen, _mockRxBuf.data(), _mockRxBuf.size());
        _rxLen += _mockRxBuf.size();
        _mockRxBuf.clear();
    }
#endif

    if (_rxLen == 0) return false;

    // Look for a complete JSON frame (terminated by newline or by finding
    // a complete JSON object). For simplicity, we look for a null terminator
    // or a newline character which the E22 appends in some configurations.
    // If no delimiter is found within MAX_PACKET_LEN bytes, treat it as
    // a complete frame (the E22 may not add delimiters in raw mode).
    size_t frameLen = 0;
    bool foundDelimiter = false;

    for (size_t i = 0; i < _rxLen && i < MAX_PACKET_LEN; ++i) {
        if (_rxBuf[i] == '\n' || _rxBuf[i] == '\0') {
            frameLen = i;
            foundDelimiter = true;
            break;
        }
    }

    if (!foundDelimiter) {
        // No delimiter: if we have a reasonable amount of data, try to parse it
        frameLen = (_rxLen > MAX_PACKET_LEN) ? MAX_PACKET_LEN : _rxLen;
    }

    if (frameLen == 0) return false;

    // Null-terminate and deliver
    _rxBuf[frameLen] = '\0';
    payloadOut = _rxBuf;

    // Advance the buffer past this frame
    size_t consumed = frameLen + (foundDelimiter ? 1 : 0);
    if (consumed < _rxLen) {
        memmove(_rxBuf, _rxBuf + consumed, _rxLen - consumed);
    }
    _rxLen -= consumed;

    // E22 does not provide RSSI/SNR metadata (unlike SPI radios). Return
    // reasonable defaults. If real RSSI/SNR is needed, consider upgrading
    // to an SPI radio that provides link quality metadata.
    rssiOut = -85.0f;  // placeholder
    snrOut = 0.0f;     // placeholder

    return true;
}

// ---------------------------------------------------------------------------
// Mesh routing (unchanged from previous version — protocol-level logic)
// ---------------------------------------------------------------------------

bool LoRaManager::processMeshRouting(const String& incomingPayload, String& forwardPayloadOut, TelemetryData& extractedTelemetryOut) {
    MeshPacket packet;
    if (!PacketManager::deserializeMesh(incomingPayload, packet)) {
        return false;
    }

    // ---- Mesh security: open or drop (no fail-open). ----
    if (_security.enabled()) {
        if (!packet.isAdv) {
            if (packet.ct.empty()) {
                Serial.println("[LoRaManager] SECURITY: plaintext data frame rejected (security enabled).");
                return false;
            }
            std::string plain;
            if (!_security.openData(packet.telemetry.nodeId, packet.seq, packet.ct,
                                    packet.isRetry, plain)) {
                Serial.println("[LoRaManager] SECURITY: frame rejected (auth failure or replay).");
                return false;
            }
            TelemetryData inner;
            if (!PacketManager::deserializeTelemetry(String(plain.c_str()), inner)) {
                Serial.println("[LoRaManager] SECURITY: decrypted payload failed plausibility validation.");
                return false;
            }
            if (inner.nodeId != packet.telemetry.nodeId) {
                Serial.println("[LoRaManager] SECURITY: decrypted origin mismatch, dropped.");
                return false;
            }
            packet.telemetry = inner;
        }
    } else {
        if (!packet.ct.empty()) {
            Serial.println("[LoRaManager] SECURITY: encrypted frame rejected (security disabled).");
            return false;
        }
    }

    extractedTelemetryOut = packet.telemetry;
    const std::string origin = packet.telemetry.nodeId;

    // ---- FADCR path ----
    if (_fadcrEnabled) {
        if (packet.isAdv) {
            if (_gatewayRole) return false;
            if (packet.sender.empty()) return false;
            _router.observeLink(packet.sender.c_str(), true, millis());
            const double localCost = packet.advCost + _router.linkEtx(packet.sender.c_str());
            _router.learnRoute(origin.c_str(), packet.sender.c_str(), localCost, millis(),
                               (double)fadcr::ROUTE_VALIDITY_MS, -120.0, 0.0,
                               (uint8_t)(packet.hops + 1));
            if (isDuplicate(origin, packet.seq)) return false;
            addToSeenCache(origin, packet.seq);
            if (packet.hops >= MESH_ADV_MAX_HOPS) return false;
            packet.hops++;
            packet.sender = _ownNodeId;
            packet.advCost = localCost;
            packet.nextHop.clear();
            return PacketManager::serializeMesh(packet, forwardPayloadOut);
        }

        // Data frames.
        if (!packet.nextHop.empty() && packet.nextHop != _ownNodeId
                && packet.nextHop != FLOOD_TAG) {
            return false;
        }

        if (isDuplicate(origin, packet.seq)) return false;
        addToSeenCache(origin, packet.seq);

        if (!packet.sender.empty() && packet.nextHop == _ownNodeId) {
            _router.observeLink(packet.sender.c_str(), true, millis());
        }

        if (_gatewayRole) return false;

        if (packet.hops >= MESH_MAX_HOPS) {
            Serial.print("[LoRaManager] Discarding packet from ");
            Serial.print(origin.c_str());
            Serial.print(" - Max hop count exceeded (>= ");
            Serial.print((int)MESH_MAX_HOPS);
            Serial.println(").");
            return false;
        }

        if (!packet.isRetry && packet.nextHop != FLOOD_TAG) {
            packet.nextHop = chooseNextHop();
            adaptLinkToHop(packet.nextHop);
        }
        packet.hops++;
        packet.sender = _ownNodeId;
        return PacketManager::serializeMesh(packet, forwardPayloadOut);
    }

    // ---- Legacy flood path ----
    if (isDuplicate(packet.telemetry.nodeId, packet.seq)) {
        return false;
    }
    addToSeenCache(packet.telemetry.nodeId, packet.seq);

    if (packet.hops >= MESH_MAX_HOPS) {
        Serial.print("[LoRaManager] Discarding packet from ");
        Serial.print(packet.telemetry.nodeId.c_str());
        Serial.print(" - Max hop count exceeded (>= ");
        Serial.print((int)MESH_MAX_HOPS);
        Serial.println(").");
        return false;
    }

    packet.hops++;
    
    if (PacketManager::serializeMesh(packet, forwardPayloadOut)) {
        return true;
    }
    
    return false;
}

// ---------------------------------------------------------------------------
// Dedup cache
// ---------------------------------------------------------------------------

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
    // Native: inject into the mock RX buffer
    _mockRxBuf = testPayload;
#else
    (void)testPayload;
#endif
}
