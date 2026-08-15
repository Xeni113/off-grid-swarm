#include "config_manager.h"

ConfigManager::ConfigManager() {
    resetToDefaults();
}

void ConfigManager::resetToDefaults() {
    _config.nodeId = "";
    _config.loraFrequency = 865.5f;   // V1 India SRD band (865–867 MHz) — G12 resolved
    _config.loraBandwidth = 125.0f;
    _config.loraSpreadingFactor = 9;
    _config.loraCodingRate = 7;
    _config.loraSyncWord = 0x12;
    _config.loraTxPower = 20;
    _config.txIntervalMs = 300000;      // 5 minutes
    _config.alarmIntervalMs = 30000;    // 30 seconds
    _config.waterAlarmThresholdMm = 200; // 200 mm
    _config.simulatedMode = false;      // Field firmware never fabricates sensor data
    _config.assetProtectionEnabled = true;
    _config.deploymentLatX1e6 = 0;
    _config.deploymentLonX1e6 = 0;
    _config.geofenceRadiusM = 500;
    _config.mountTiltDeg = 0.0f;
    _config.enclosureSwitchFitted = false;
}

bool ConfigManager::begin() {
    if (_isInitialized) return true;
    
    // NVS namespace: "offgrid_swarm"
    if (!_prefs.begin("offgrid_swarm", false)) {
        return false;
    }
    
    // Load config from NVS, if keys don't exist, default values are used
    String storedNodeId = _prefs.getString("node_id", _config.nodeId.c_str());
    _config.nodeId = storedNodeId.c_str();
    if (_config.nodeId.empty()) {
#if defined(TARGET_ESP32)
        uint64_t mac = ESP.getEfuseMac();
        char nodeId[14];
        snprintf(nodeId, sizeof(nodeId), "N%012llX", (unsigned long long)(mac & 0xFFFFFFFFFFFFULL));
        _config.nodeId = nodeId;
#else
        _config.nodeId = "NATIVE000001";
#endif
        _prefs.putString("node_id", _config.nodeId.c_str());
    }
    _config.loraFrequency = _prefs.getUInt("lora_freq_x10", (uint32_t)(_config.loraFrequency * 10)) / 10.0f;
    _config.loraBandwidth = _prefs.getUInt("lora_bw_x10", (uint32_t)(_config.loraBandwidth * 10)) / 10.0f;
    _config.loraSpreadingFactor = _prefs.getUInt("lora_sf", _config.loraSpreadingFactor);
    _config.loraCodingRate = _prefs.getUInt("lora_cr", _config.loraCodingRate);
    _config.loraSyncWord = _prefs.getUInt("lora_sync", _config.loraSyncWord);
    _config.loraTxPower = (int8_t)_prefs.getUInt("lora_pwr", (uint32_t)_config.loraTxPower);
    _config.txIntervalMs = _prefs.getUInt("tx_int", _config.txIntervalMs);
    _config.alarmIntervalMs = _prefs.getUInt("al_int", _config.alarmIntervalMs);
    _config.waterAlarmThresholdMm = _prefs.getUInt("w_thresh", _config.waterAlarmThresholdMm);
    _config.simulatedMode = _prefs.getBool("sim_mode", _config.simulatedMode);
    _config.assetProtectionEnabled = _prefs.getBool("ap_enabled", _config.assetProtectionEnabled);
    _config.deploymentLatX1e6 = (int32_t)_prefs.getInt("dep_lat", _config.deploymentLatX1e6);
    _config.deploymentLonX1e6 = (int32_t)_prefs.getInt("dep_lon", _config.deploymentLonX1e6);
    _config.geofenceRadiusM = _prefs.getUInt("geo_rad", _config.geofenceRadiusM);
    _config.mountTiltDeg = (float)_prefs.getUInt("mount_tilt_x10", (uint32_t)(_config.mountTiltDeg * 10)) / 10.0f;
    _config.enclosureSwitchFitted = _prefs.getBool("enc_sw", _config.enclosureSwitchFitted);
    
    _isInitialized = true;
    return true;
}

bool ConfigManager::updateConfig(const NodeConfig& newConfig) {
    if (!_isInitialized) {
        if (!begin()) return false;
    }
    
    _config = newConfig;
    
    // Save keys to NVS
    _prefs.putString("node_id", _config.nodeId.c_str());
    _prefs.putUInt("lora_freq_x10", (uint32_t)(_config.loraFrequency * 10));
    _prefs.putUInt("lora_bw_x10", (uint32_t)(_config.loraBandwidth * 10));
    _prefs.putUInt("lora_sf", _config.loraSpreadingFactor);
    _prefs.putUInt("lora_cr", _config.loraCodingRate);
    _prefs.putUInt("lora_sync", _config.loraSyncWord);
    _prefs.putUInt("lora_pwr", (uint32_t)_config.loraTxPower);
    _prefs.putUInt("tx_int", _config.txIntervalMs);
    _prefs.putUInt("al_int", _config.alarmIntervalMs);
    _prefs.putUInt("w_thresh", _config.waterAlarmThresholdMm);
    _prefs.putBool("sim_mode", _config.simulatedMode);
    _prefs.putBool("ap_enabled", _config.assetProtectionEnabled);
    _prefs.putInt("dep_lat", _config.deploymentLatX1e6);
    _prefs.putInt("dep_lon", _config.deploymentLonX1e6);
    _prefs.putUInt("geo_rad", _config.geofenceRadiusM);
    _prefs.putUInt("mount_tilt_x10", (uint32_t)(_config.mountTiltDeg * 10));
    _prefs.putBool("enc_sw", _config.enclosureSwitchFitted);
    
    return true;
}

bool ConfigManager::setNodeId(const std::string& nodeId) {
    if (nodeId.empty() || nodeId.length() > 16) return false;
    _config.nodeId = nodeId;
    if (_isInitialized) {
        _prefs.putString("node_id", nodeId.c_str());
    }
    return true;
}

bool ConfigManager::setSimulatedMode(bool enabled) {
    _config.simulatedMode = enabled;
    if (_isInitialized) {
        _prefs.putBool("sim_mode", enabled);
    }
    return true;
}

bool ConfigManager::setFrequency(float mhz) {
    if (mhz < 410.0f || mhz > 928.0f) return false;
    _config.loraFrequency = mhz;
    if (_isInitialized) _prefs.putUInt("lora_freq_x10", (uint32_t)(mhz * 10));
    return true;
}

bool ConfigManager::setTxIntervalMs(uint32_t ms) {
    if (ms < 1000 || ms > 86400000) return false;
    _config.txIntervalMs = ms;
    if (_isInitialized) _prefs.putUInt("tx_int", ms);
    return true;
}

bool ConfigManager::setAlarmIntervalMs(uint32_t ms) {
    if (ms < 1000 || ms > 86400000) return false;
    _config.alarmIntervalMs = ms;
    if (_isInitialized) _prefs.putUInt("al_int", ms);
    return true;
}

bool ConfigManager::setWaterThresholdMm(uint32_t mm) {
    if (mm > 100000) return false;
    _config.waterAlarmThresholdMm = mm;
    if (_isInitialized) _prefs.putUInt("w_thresh", mm);
    return true;
}

bool ConfigManager::setTxPower(int8_t dbm) {
    if (dbm < -9 || dbm > 22) return false;
    _config.loraTxPower = dbm;
    if (_isInitialized) _prefs.putUInt("lora_pwr", (uint32_t)dbm);
    return true;
}

bool ConfigManager::setSpreadingFactor(uint8_t sf) {
    if (sf < 5 || sf > 12) return false;
    _config.loraSpreadingFactor = sf;
    if (_isInitialized) _prefs.putUInt("lora_sf", sf);
    return true;
}

bool ConfigManager::setDeployment(double lat, double lon) {
    if (!geo::Location::isValidLat(lat) || !geo::Location::isValidLon(lon)) return false;
    _config.deploymentLatX1e6 = (int32_t)(lat * 1e6);
    _config.deploymentLonX1e6 = (int32_t)(lon * 1e6);
    if (_isInitialized) {
        _prefs.putInt("dep_lat", _config.deploymentLatX1e6);
        _prefs.putInt("dep_lon", _config.deploymentLonX1e6);
    }
    return true;
}

bool ConfigManager::setGeofenceRadiusM(uint32_t m) {
    if (m < 10 || m > 100000) return false;
    _config.geofenceRadiusM = m;
    if (_isInitialized) _prefs.putUInt("geo_rad", m);
    return true;
}

bool ConfigManager::setAssetProtection(bool enabled) {
    _config.assetProtectionEnabled = enabled;
    if (_isInitialized) _prefs.putBool("ap_enabled", enabled);
    return true;
}

bool ConfigManager::setMountTiltDeg(float deg) {
    if (deg < -90.0f || deg > 90.0f) return false;
    _config.mountTiltDeg = deg;
    if (_isInitialized) _prefs.putUInt("mount_tilt_x10", (uint32_t)(deg * 10));
    return true;
}

bool ConfigManager::setEnclosureSwitchFitted(bool fitted) {
    _config.enclosureSwitchFitted = fitted;
    if (_isInitialized) _prefs.putBool("enc_sw", fitted);
    return true;
}

bool ConfigManager::getDeployment(geo::Location& out) const {
    if (_config.deploymentLatX1e6 == 0 && _config.deploymentLonX1e6 == 0) return false;
    out = geo::Location{
        (double)_config.deploymentLatX1e6 / 1e6,
        (double)_config.deploymentLonX1e6 / 1e6,
        true};
    return out.isReasonable();
}

bool ConfigManager::getAlarmLatch() {
    if (!_isInitialized) return false;
    return _prefs.getBool("alarm_latch", false);
}

void ConfigManager::setAlarmLatch(bool latched) {
    if (_isInitialized) {
        _prefs.putBool("alarm_latch", latched);
    }
}

uint8_t ConfigManager::getAssetFlags() {
    if (!_isInitialized) return 0;
    return (uint8_t)_prefs.getUChar("ap_flags", 0);
}

void ConfigManager::setAssetFlags(uint8_t flags) {
    if (_isInitialized) {
        _prefs.putUChar("ap_flags", flags);
    }
}
