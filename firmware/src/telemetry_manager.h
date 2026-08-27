#ifndef TELEMETRY_MANAGER_H
#define TELEMETRY_MANAGER_H

#include "config_manager.h"
#include "power_manager.h"
#include "sensor_manager.h"
#include "lora_manager.h"
#include "packet_manager.h"

#include "asset_protection/tamper_manager/tamper_manager.h"
#include "asset_protection/geofence_manager/geofence_manager.h"
#include "asset_protection/recovery_manager/recovery_manager.h"
#include "asset_protection/battery_recovery_manager/battery_recovery_manager.h"
#include "asset_protection/node_recovery_database/node_recovery_database.h"
#include "asset_protection/gps_interface.h"

class TelemetryManager {
private:
    ConfigManager _configMgr;
    PowerManager _powerMgr;
    SensorManager _sensorMgr;
    LoRaManager _loraMgr;

    uint32_t _lastTxTimeMs = 0;
    uint32_t _lastAdvMs = 0;      // last gateway ROUTE_ADV origination (FADCR)
    uint32_t _sleepAtMs = 0;      // when set, enter deep sleep at/after this time
    bool _isAlarmState = false;   // latched across reset via NVS
    bool _radioOk = true;         // false => sensing-only mode (FAULT_RADIO)

    // In-window TX retry after a failed broadcast (fresh frame each wake anyway)
    TelemetryData _lastTelemetry;
    bool _txRetryPending = false;
    uint32_t _txRetryAtMs = 0;
    uint8_t _txRetryCount = 0;

    // Serial provisioning input buffer (ESP32 only)
    String _serialLine;

    // ---- Asset protection ----
    ap::TamperManager _tamperMgr;
    ap::GeofenceManager _geofenceMgr;
    ap::RecoveryManager _recoveryMgr;
    ap::BatteryRecoveryManager _batteryRecovery;
    ap::NodeRecoveryDatabase _recoveryDb;
    ap::GpsInterface _gps;
    bool _apEnabled = false;
    bool _gpsAvailable = false;
    uint32_t _lastGeoCheckMs = 0;
    uint32_t _lastRecoveryDbPersistMs = 0;
    uint32_t _lastAssetFlagsSaveMs = 0;

    void feedAssetProtection(uint32_t nowMs);
    void checkGeofence(uint32_t nowMs);
    void handleCommand(const CommandPacket& cmd);
    void persistAssetState(uint32_t nowMs);
    bool readEnclosureSwitch() const;
    void applyRecoveryCommand(const std::string& cmd, uint32_t nowMs);
    void sendEmergencySave(uint32_t nowMs);

    static constexpr uint32_t RX_WINDOW_MS = 3000;   // post-TX listening window
    static constexpr uint32_t TX_RETRY_DELAY_MS = 5000;
    static constexpr uint8_t MAX_TX_RETRIES = 2;
    static constexpr uint32_t GEOFENCE_CHECK_MS = 60000;   // once per minute max
    static constexpr uint32_t RECOVERY_DB_PERSIST_MS = 60000;
    static constexpr uint32_t ASSET_FLAGS_SAVE_MS = 60000;

    // Process incoming packet forwarding and serial printouts
    void handleIncomingPackets();

    // Gather sensor readings and broadcast telemetry (forceTx permits the
    // one-shot CRITICAL final packet)
    void collectAndSend(bool forceTx = false);

    // Energy-aware report cadence (per POWER_MANAGEMENT.md)
    uint32_t selectIntervalMs() const;

    // Enter deep sleep once the RX window has elapsed
    void scheduleSleep();

    // Is this frame an alarm under current thresholds?
    bool isAlarmFrame(const TelemetryData& t) const;

    // Serial provisioning commands (NODE/FREQ/TX/ALARM/THRESH/PWR/SF/SIM/SAVE/STATUS/RESET)
    void processSerialInput();
    void applySerialCommand(const String& line);
    void printConfigStatus();

public:
    TelemetryManager();

    // Initialize all sub-managers. Fails only on config/power failure;
    // sensor and radio failures degrade to fault-flagged sensing-only mode.
    bool begin();

    // Runs the main state machine loop (call this in main loop())
    void update();

    // Getters for individual managers (useful for testing)
    ConfigManager& getConfigManager() { return _configMgr; }
    PowerManager& getPowerManager() { return _powerMgr; }
    SensorManager& getSensorManager() { return _sensorMgr; }
    LoRaManager& getLoRaManager() { return _loraMgr; }

    bool isAlarmActive() const { return _isAlarmState; }
    bool isRadioHealthy() const { return _radioOk; }
};

#endif // TELEMETRY_MANAGER_H
