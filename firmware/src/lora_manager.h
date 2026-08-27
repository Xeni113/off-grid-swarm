#ifndef LORA_MANAGER_H
#define LORA_MANAGER_H

#include "hal_interface.h"
#include "packet_manager.h"
#include "fadcr_router.h"
#include "mesh_security.h"
#include "link_adaptation.h"

#if defined(TARGET_ESP32)
#include <Arduino.h>
#include <Preferences.h>
#include "e22_serial_abstraction.h"
#else
#include "mocks/Arduino.h"
#include "mocks/Preferences.h"
#include "mocks/e22_serial_mock.h"
#endif

#include <string>
#include <vector>

struct SeenPacket {
    std::string nodeId;
    uint16_t seq;
};

class LoRaManager {
private:
    bool _initialized = false;
    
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
    // FADCR flood-fallback marker on the wire — mirrors the simulator's
    // FLOOD_TAG (simulation/mesh_simulator.py). An empty nextHop means
    // "unstamped" (legacy/origin); "FLOOD" means "explicit flood fallback".
    static constexpr const char* FLOOD_TAG = "FLOOD";
    // Gateway ROUTE_ADV period — simulator ROUTE_ADV_PERIOD_MS (10 min).
    static constexpr uint32_t ROUTE_ADV_PERIOD_MS = 600000;

    // Maximum accepted frame length. Encrypted data frames carry the base64
    // ciphertext in "ct" (<= MESH_MAX_CT_B64 chars) on top of the clear
    // routing header, so the bound is raised from 512 to 768 (see
    // docs/MESH_SECURITY_REPORT.md for measured frame sizes and airtime).
    static constexpr size_t MAX_PACKET_LEN = 768;

    LoRaManager();
    ~LoRaManager();

    // Initialize the E22-400T22S LoRa module via UART AT commands.
    bool begin(float freq, float bw, uint8_t sf, uint8_t cr, uint8_t sync, int8_t power);

    // FADCR wiring (called by TelemetryManager::begin from NodeConfig).
    void setNodeId(const std::string& nodeId) {
        _ownNodeId = nodeId;
        _security.setNodeId(nodeId);
    }
    void setFadcrEnabled(bool enabled) { _fadcrEnabled = enabled; }
    void setGatewayRole(bool gateway) { _gatewayRole = gateway; }
    bool fadcrEnabled() const { return _fadcrEnabled; }
    bool gatewayRole() const { return _gatewayRole; }

    // Adaptive LoRa link optimization (docs/LINK_ADAPTATION_REPORT.md).
    // linkAdapt = master switch; adaptiveSf gates SPREADING FACTOR
    // application only. TX power applies whenever the engine runs.
    void setLinkAdaptEnabled(bool enabled) { _linkAdaptEnabled = enabled; }
    void setAdaptiveSfEnabled(bool enabled) { _adaptiveSf = enabled; }
    bool linkAdaptEnabled() const { return _linkAdaptEnabled; }
    bool adaptiveSfEnabled() const { return _adaptiveSf; }
    linkadapt::LinkAdaptationEngine& linkAdaptEngine() { return _engine; }

    // Mesh security wiring (called by TelemetryManager::begin from NodeConfig
    // + ConfigManager::getSecurityKey).
    void configureSecurity(bool enabled, const uint8_t key[32], uint32_t netId) {
        _security.configure(key, netId, enabled);
    }
    bool securityEnabled() const { return _security.enabled(); }
    MeshSecurityManager& security() { return _security; }
    bool tryOpenCommand(const std::string& payload, CommandPacket& out) {
        if (!_security.enabled()) return false;
        return _security.openCommand(payload, out);
    }

    // FADCR stats/state accessors (tests + Phase 7 report).
    fadcr::FadcrRouter& router() { return _router; }
    const fadcr::FadcrRouter& router() const { return _router; }
    uint32_t failovers() const { return _failovers; }
    uint32_t floodFallbacks() const { return _floodFallbacks; }

    // Gateway role: originate a ROUTE_ADV (route advertisement) per the
    // simulator's schedule_route_advs (adv_cost 0, broadcast, hop budget
    // MESH_ADV_MAX_HOPS). Returns false if not a gateway.
    bool sendRouteAdv();

    // Transmit a raw string payload over LoRa via E22 UART.
    bool transmitRaw(const String& payload);

    // Command the E22-400T22S into its lowest-power sleep mode (M0=1, M1=1)
    // before the ESP32 enters deep sleep. In sleep mode the module draws
    // ~4 µA. The ESP32 cold-boots after esp_deep_sleep_start() and
    // LoRaManager::begin() re-initializes the radio (wake via re-init).
    bool sleep();

    // Formats and sends a local node's telemetry as a new Mesh Packet (seq incremented)
    bool sendTelemetryMesh(const TelemetryData& telemetry);

    // Poll for incoming packet, returns true if a packet was read
    bool pollReceive(String& payloadOut, float& rssiOut, float& snrOut);

    // Process mesh routing for incoming packets
    // If packet needs forwarding, returns true and populates forwardPayloadOut
    bool processMeshRouting(const String& incomingPayload, String& forwardPayloadOut, TelemetryData& extractedTelemetryOut);

    // Helper for debugging/testing
    void injectTestPacket(const std::string& testPayload);

#if !defined(TARGET_ESP32)
    // Test helpers: the payload of the most recent transmitRaw() call.
    std::string mockLastTransmit() const { return _mockLastTx; }
    // Test helper: inject bytes as if received from E22 UART.
    void mockInjectRx(const std::string& data) {
        _mockRxBuf = data;
    }
    // Test helpers: radio settings applied by the adaptive engine.
    uint8_t mockAppliedSf() const { return _engine.sf(); }
    int8_t mockAppliedPower() const { return _engine.power(); }
    int mockSetOutputPowerCalls() const { return _mockPowerCalls; }
    int mockSetSpreadingFactorCalls() const { return _mockSfCalls; }
#endif

private:
    // E22-400T22S AT command configuration.
    // Sends AT+PARAM=<value> commands in Configuration Mode to set:
    //   - Air data rate (determines SF, BW, CR on the E22)
    //   - TX power
    //   - Serial interface baud rate
    //   - Channel/frequency
    bool configureE22(float freq, float bw, uint8_t sf, uint8_t cr,
                      uint8_t sync, int8_t power);

    // Map LoRa parameters to E22 air data rate code.
    // E22 air data rate encodes SF+BW+CR as a single byte.
    uint8_t mapAirDataRate(uint8_t sf, float bw, uint8_t cr);

    // Map TX power (dBm) to E22 power register value.
    // E22 supports 22 dBm (default) or 13 dBm in some modes.
    uint8_t mapTxPower(int8_t powerDbm);

    // FADCR: best learned route toward the (first) known gateway.
    std::string chooseNextHop();

    // Adaptive link: feed the engine the metrics of the link toward nextHop
    void adaptLinkToHop(const std::string& nextHop);

    // Apply the engine's current operating point to the radio.
    // NOTE: E22 does not support runtime SF/power changes via AT commands
    // without re-entering config mode. The adaptive engine records decisions
    // but SF/power are set at boot via configureE22(). This is documented
    // as a known limitation of the E22 UART architecture vs SPI radios.
    void applyAdaptedRadio();

    fadcr::FadcrRouter _router;
    bool _fadcrEnabled = false;
    bool _gatewayRole = false;

    // Adaptive link optimization state.
    linkadapt::LinkAdaptationEngine _engine;
    bool _linkAdaptEnabled = false;
    bool _adaptiveSf = false;
    std::string _ownNodeId;
    uint16_t _advSeq = 0;
    uint32_t _failovers = 0;
    uint32_t _floodFallbacks = 0;

    // Mesh security: TX sequence counter persistence.
    static constexpr uint32_t SEQ_RESERVE_ON_BOOT = 64;
    static constexpr uint32_t SEQ_CHECKPOINT_EVERY = 64;
    Preferences _prefs;
    MeshSecurityManager _security;

    // Receive buffer for pollReceive (built from E22 UART reads).
    static constexpr size_t RX_BUF_SIZE = 1024;
    char _rxBuf[RX_BUF_SIZE];
    size_t _rxLen = 0;

#if !defined(TARGET_ESP32)
    // Native test: captured TX payload + injected RX buffer
    std::string _mockLastTx;
    std::string _mockRxBuf;
    int _mockPowerCalls = 0;
    int _mockSfCalls = 0;
#endif
};

#endif // LORA_MANAGER_H
