#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include "hal_interface.h"
#include "asset_protection/geo_types.h"

#if defined(TARGET_ESP32)
#include <Arduino.h>
#include <Preferences.h>
#else
#include "mocks/Arduino.h"
#include "mocks/Preferences.h"
#endif

#include <string>

struct NodeConfig {
    std::string nodeId;
    float loraFrequency;      // in MHz (e.g. 865.5 — V1 India band)
    float loraBandwidth;      // in kHz (e.g. 125.0)
    uint8_t loraSpreadingFactor; // 5 to 12
    uint8_t loraCodingRate;      // 5 to 8
    uint8_t loraSyncWord;
    int8_t loraTxPower;          // in dBm (-9 to 22)
    uint32_t txIntervalMs;       // normal report interval
    uint32_t alarmIntervalMs;    // fast reporting when flooded
    uint32_t waterAlarmThresholdMm; // water height in mm to trigger alarm
    bool simulatedMode;          // use mock/simulated sensor readings

    // FADCR route-aware forwarding (firmware FADCR port; flood retained as the
    // explicit fallback when no route exists). Disable for legacy flood-only.
    bool fadcrRouting = true;
    // Gateway/sink role: originates ROUTE_ADVs, never learns routes or
    // re-floods data (simulator ROLE_GATEWAY semantics).
    bool gatewayRole = false;

    // Asset protection (geofence + tamper)
    bool assetProtectionEnabled = true;
    int32_t deploymentLatX1e6 = 0;   // deployment latitude  deg * 1e6 (0 = unset)
    int32_t deploymentLonX1e6 = 0;   // deployment longitude deg * 1e6 (0 = unset)
    uint32_t geofenceRadiusM = 500;  // allowed radius around deployment
    float mountTiltDeg = 0.0f;       // expected tilt when mounted (buoy = upright)
    bool enclosureSwitchFitted = false; // reed/microswitch on the lid is fitted

    // Mesh security (docs/MESH_SECURITY_REPORT.md): ChaCha20-Poly1305
    // authenticated encryption of telemetry payloads. The 256-bit key is
    // stored separately (ConfigManager::getSecurityKey / KEY= provisioning);
    // the network id partitions the nonce space across networks.
    bool securityEnabled = true;
    uint32_t securityNetId = 0x4F475352; // "OFSR" (dev default; provisioning data)

    // Adaptive LoRa link optimization (docs/LINK_ADAPTATION_REPORT.md): the
    // engine selects an operating point (SF, TX power) per link quality.
    // `linkAdapt` is the master switch; `adaptiveSf` gates SPREADING FACTOR
    // application only. TX power (receiver-agnostic) applies whenever the
    // engine runs. SF is gated because the E22 listens on a single SF: an
    // uncoordinated SF change would make neighbors unable to hear this node,
    // so SF adaptation stays OFF by default until a coordination policy
    // exists (docs/LINK_ADAPTATION_REPORT.md section 3).
    // NOTE: The E22 UART module does not support runtime SF changes without
    // re-entering Configuration Mode. This gate is retained for future SPI
    // radio upgrades.
    bool linkAdapt = true;
    bool adaptiveSf = false;
};

class ConfigManager {
private:
    NodeConfig _config;
    Preferences _prefs;
    bool _isInitialized = false;

public:
    ConfigManager();
    
    // Initialize storage and load settings
    bool begin();
    
    // Read current configuration
    const NodeConfig& getConfig() const { return _config; }
    
    // Write configuration changes to NVS
    bool updateConfig(const NodeConfig& newConfig);
    
    // Restore default settings
    void resetToDefaults();
    
    // Individual parameter updates (validated; persist immediately when initialized)
    bool setNodeId(const std::string& nodeId);
    bool setSimulatedMode(bool enabled);
    bool setFrequency(float mhz);          // 410.0 .. 928.0
    bool setTxIntervalMs(uint32_t ms);     // 1000 .. 86400000
    bool setAlarmIntervalMs(uint32_t ms);  // 1000 .. 86400000
    bool setWaterThresholdMm(uint32_t mm); // 0 .. 100000
    bool setTxPower(int8_t dbm);           // -9 .. +22
    bool setSpreadingFactor(uint8_t sf);   // 5 .. 12

    // Asset protection
    bool setDeployment(double lat, double lon);  // valid lat/lon, persisted
    bool setGeofenceRadiusM(uint32_t m);         // 10 .. 100000
    bool setAssetProtection(bool enabled);
    bool setMountTiltDeg(float deg);             // -90 .. +90
    bool setEnclosureSwitchFitted(bool fitted);
    bool setFadcrRouting(bool enabled);
    bool setGatewayRole(bool enabled);
    bool setSecurityEnabled(bool enabled);
    bool setSecurityNetId(uint32_t netId);
    bool setLinkAdapt(bool enabled);
    bool setAdaptiveSf(bool enabled);
    bool getDeployment(geo::Location& out) const; // false if not configured

    // Mesh security key provisioning (NVS "sec_key", 64 hex chars = 32 bytes).
    // Until provisioned, a documented development default key is returned;
    // production nodes MUST be provisioned with a unique network key via the
    // serial KEY=<64 hex> command before deployment (MESH_SECURITY_REPORT.md).
    static constexpr size_t SECURITY_KEY_LEN = 32;
    bool getSecurityKey(uint8_t out[SECURITY_KEY_LEN]);
    bool setSecurityKeyHex(const std::string& hex64);
    bool hasProvisionedKey();

    // Alarm latch persistence (ALARM survives reset per NODE_STATE_MACHINE.md)
    bool getAlarmLatch();
    void setAlarmLatch(bool latched);

    // Asset-protection latch persistence (tamper flags + geofence breach)
    uint8_t getAssetFlags();
    void setAssetFlags(uint8_t flags);
};

#endif // CONFIG_MANAGER_H
