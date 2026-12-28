#include "telemetry_manager.h"

#include <cstdlib>

TelemetryManager::TelemetryManager() {}

bool TelemetryManager::begin()
{
    Serial.println("[TelemetryManager] Starting Swarm Node initialization...");

    if (!_configMgr.begin())
    {
        Serial.println("[TelemetryManager] ERROR: ConfigManager failed to initialize.");
        return false;
    }

    if (!_powerMgr.begin())
    {
        Serial.println("[TelemetryManager] ERROR: PowerManager failed to initialize.");
        return false;
    }

    const NodeConfig &cfg = _configMgr.getConfig();

    // ALARM latch survives deep sleep / reset (NODE_STATE_MACHINE.md).
    _isAlarmState = _configMgr.getAlarmLatch();

    // Power up peripheral rails to boot sensors/LoRa
    _powerMgr.setPeripheralPower(true);

    // Sensor failure is NOT fatal: it is surfaced as a fault flag in telemetry.
    if (!_sensorMgr.begin(false))
    {
        Serial.println("[TelemetryManager] SENSOR_ERROR: sensor initialization failed; fault-flagged telemetry will be sent.");
    }

    // Radio failure degrades to sensing-only mode instead of bricking the node.
    _radioOk = _loraMgr.begin(cfg.loraFrequency, cfg.loraBandwidth, cfg.loraSpreadingFactor,
                              cfg.loraCodingRate, cfg.loraSyncWord, cfg.loraTxPower);
    if (!_radioOk)
    {
        Serial.println("[TelemetryManager] WARNING: LoRa init failed; continuing sensing-only (FAULT_RADIO).");
    }

    // ---- FADCR routing (firmware FADCR port; flood retained as fallback) ----
    _loraMgr.setNodeId(cfg.nodeId);
    _loraMgr.setFadcrEnabled(cfg.fadcrRouting);
    _loraMgr.setGatewayRole(cfg.gatewayRole);
    Serial.print("[TelemetryManager] FADCR routing ");
    Serial.println(cfg.gatewayRole ? "ENABLED (gateway/sink role)." : "ENABLED.");

    // ---- Adaptive LoRa link optimization (docs/LINK_ADAPTATION_REPORT.md) ----
    _loraMgr.setLinkAdaptEnabled(cfg.linkAdapt);
    _loraMgr.setAdaptiveSfEnabled(cfg.adaptiveSf);
    Serial.print("[TelemetryManager] Adaptive link ");
    Serial.print(cfg.linkAdapt ? "ENABLED" : "DISABLED");
    Serial.print(" (SF application ");
    Serial.print(cfg.adaptiveSf ? "ENABLED" : "GATED - single-SF RX constraint");
    Serial.println(")");

    // ---- Mesh security (ChaCha20-Poly1305 authenticated encryption) ----
    uint8_t securityKey[MeshSecurityManager::KEY_LEN];
    _configMgr.getSecurityKey(securityKey);
    _loraMgr.configureSecurity(cfg.securityEnabled, securityKey, cfg.securityNetId);
    Serial.print("[TelemetryManager] Mesh security ");
    Serial.print(cfg.securityEnabled ? "ENABLED" : "DISABLED");
    Serial.print(" (net ");
    Serial.print((unsigned long)cfg.securityNetId);
    Serial.print(", key ");
    Serial.print(_configMgr.hasProvisionedKey() ? "provisioned" : "DEV-DEFAULT");
    Serial.println(")");
    if (cfg.securityEnabled && !_configMgr.hasProvisionedKey())
    {
        Serial.println("[TelemetryManager] WARNING: using the development default key - provision a network key via KEY=<64 hex> before deployment.");
    }

    // Set sensor physical parameters
    _sensorMgr.setSensorHeightMm(3000); // 3m installation height default

    // ---- Asset protection initialization ----
    _apEnabled = cfg.assetProtectionEnabled;
    if (_apEnabled)
    {
        geo::Location deploy;
        if (_configMgr.getDeployment(deploy))
        {
            ap::GeofenceManager::Config gc;
            gc.deployment = deploy;
            gc.radiusM = cfg.geofenceRadiusM;
            _geofenceMgr.setConfig(gc);
        }
        const uint8_t apFlags = _configMgr.getAssetFlags();
        _tamperMgr.setPersistedFlags(apFlags & 0x0F);
        if (apFlags & 0x10)
            _geofenceMgr.restoreBreach();
        _gpsAvailable = _gps.begin();
        _recoveryDb.begin();
        _recoveryDb.loadPersisted();
        Serial.println(deploy.valid
                           ? "[AssetProtection] geofence ARMED."
                           : "[AssetProtection] geofence NOT configured (position UNKNOWN).");
        Serial.println(_gpsAvailable
                           ? "[AssetProtection] GPS available."
                           : "[AssetProtection] GPS absent; drift from IMU/RSSI evidence only.");
        if (_tamperMgr.isAlarmed() || _geofenceMgr.isBreached())
        {
            Serial.println("[AssetProtection] WARNING: tamper/geofence latch restored from NVS.");
        }
    }

    // Send immediate report on wake/startup
    _lastTxTimeMs = millis() - cfg.txIntervalMs;
    _sleepAtMs = 0;

    Serial.println("[TelemetryManager] Node initialization complete.");
    return true;
}

uint32_t TelemetryManager::selectIntervalMs() const
{
    const NodeConfig &cfg = _configMgr.getConfig();
    PowerManager::EnergyLevel energy = _powerMgr.getEnergyLevel();
    switch (energy)
    {
    case PowerManager::EnergyLevel::HEALTHY:
        return _isAlarmState ? cfg.alarmIntervalMs : cfg.txIntervalMs;
    case PowerManager::EnergyLevel::CONSERVE:
        // 900 s normal reporting; alarm cadence is preserved (safety-critical).
        return _isAlarmState ? cfg.alarmIntervalMs : 900000;
    case PowerManager::EnergyLevel::CRITICAL:
    case PowerManager::EnergyLevel::BROWNOUT_GUARD:
        // Hourly minimum wake; sensing only, no TX.
        return 3600000;
    }
    return cfg.txIntervalMs;
}

void TelemetryManager::update()
{
    PowerManager::EnergyLevel energy = _powerMgr.getEnergyLevel();
    const uint32_t nowMs = millis();

    processSerialInput();

    // Asset-protection per-loop inputs (enclosure, motion, beacon timing)
    if (_apEnabled)
    {
        feedAssetProtection(nowMs);
        checkGeofence(nowMs);
        persistAssetState(nowMs);
    }

    // Battery-critical recovery: one final fault-flagged packet + emergency save
    // before radio gating takes effect.
    if (_apEnabled)
    {
        const bool criticalNow = (energy == PowerManager::EnergyLevel::CRITICAL ||
                                  energy == PowerManager::EnergyLevel::BROWNOUT_GUARD);
        const bool recovered = (energy == PowerManager::EnergyLevel::HEALTHY ||
                                energy == PowerManager::EnergyLevel::CONSERVE);
        if (_batteryRecovery.shouldSendFinalTelemetry(criticalNow, recovered))
        {
            Serial.println("[AssetProtection] CRITICAL energy: final telemetry + emergency save.");
            sendEmergencySave(nowMs);
            collectAndSend(true);
            _lastTxTimeMs = nowMs;
            _sleepAtMs = nowMs + RX_WINDOW_MS;
        }
    }

    // Forwarding is permitted only when the radio is up and energy allows.
    if (_radioOk && PowerManager::canTransmit(energy))
    {
        handleIncomingPackets();
    }

    // In-window TX retry after a failed broadcast.
    if (_txRetryPending && _radioOk && PowerManager::canTransmit(energy) && millis() >= _txRetryAtMs)
    {
        _txRetryPending = false;
        if (_loraMgr.sendTelemetryMesh(_lastTelemetry))
        {
            Serial.println("[TelemetryManager] Broadcast retry succeeded.");
            _txRetryCount = 0;
        }
        else if (++_txRetryCount < MAX_TX_RETRIES)
        {
            _txRetryPending = true;
            _txRetryAtMs = millis() + TX_RETRY_DELAY_MS;
        }
        else
        {
            _txRetryCount = 0;
            Serial.println("[TelemetryManager] Broadcast retries exhausted this window.");
        }
    }

    // Scheduled Telemetry Broadcast Check
    uint32_t currentInterval = selectIntervalMs();
    uint32_t now = millis();

    if (now - _lastTxTimeMs >= currentInterval)
    {
        collectAndSend();
        _lastTxTimeMs = now;
        // Poll RX for a bounded window, then deep sleep until the next interval.
        _sleepAtMs = now + RX_WINDOW_MS;
    }

    scheduleSleep();

    // Small delay to prevent CPU saturation on ESP32 loop
    delay(10);
}

void TelemetryManager::scheduleSleep()
{
#if defined(TARGET_ESP32)
    if (_sleepAtMs == 0)
        return;
    uint32_t now = millis();
    if (now < _sleepAtMs)
        return;

    uint32_t interval = selectIntervalMs();
    uint32_t activeMs = now - _lastTxTimeMs;
    uint32_t sleepMs = (activeMs >= interval) ? interval : (interval - activeMs);

    if (sleepMs < 5000)
        return; // keep the loop alive during short windows

    _sleepAtMs = 0;
    Serial.print("[TelemetryManager] Deep sleep for ");
    Serial.print(sleepMs);
    Serial.println(" ms.");
    // Put the E22 LoRa module into Sleep Mode (M0=1, M1=1, ~4 µA) before
    // the ESP32 sleeps; without this the module stays in Normal Mode and the
    // 30 uA / 32 mAh/day power budget is invalid.
    // Wake is a cold boot: LoRaManager::begin() re-initializes the module.
    if (_radioOk)
        _loraMgr.sleep();
    _powerMgr.enterDeepSleep(sleepMs);
    // On ESP32 esp_deep_sleep_start() never returns; wake is a fresh boot.
    // On native builds this returns and the loop continues (test mode).
#endif
}

void TelemetryManager::handleIncomingPackets()
{
    String incomingPayload;
    float rssi = 0.0f;
    float snr = 0.0f;
    PowerManager::EnergyLevel energy = _powerMgr.getEnergyLevel();

    // Poll for received LoRa packets
    while (_loraMgr.pollReceive(incomingPayload, rssi, snr))
    {
        Serial.println("==================================================");
        Serial.print("[Mesh RX] Packet Received! RSSI: ");
        Serial.print(rssi);
        Serial.print(" dBm, SNR: ");
        Serial.print(snr);
        Serial.println(" dB");
        Serial.print("[Mesh RX Payload] ");
        Serial.println(incomingPayload);

        // Asset-protection command frames are consumed locally, never routed.
        // With mesh security enabled, commands ride as {"tgt","nonce","ct"}
        // envelopes (no fail-open: clear commands are rejected); otherwise the
        // legacy clear command codec applies.
        CommandPacket cmdPkt;
        if (_apEnabled)
        {
            const bool opened = _loraMgr.tryOpenCommand(incomingPayload.c_str(), cmdPkt);
            if (opened)
            {
                handleCommand(cmdPkt);
                continue;
            }
            if (!_loraMgr.securityEnabled() &&
                PacketManager::deserializeCommand(incomingPayload, cmdPkt))
            {
                handleCommand(cmdPkt);
                continue;
            }
        }

        String forwardPayload;
        TelemetryData extTelemetry;

        // Feed to router. If it returns true, we need to forward it.
        if (_loraMgr.processMeshRouting(incomingPayload, forwardPayload, extTelemetry))
        {
            // Last-seen tracking: every valid frame updates neighbor history.
            if (_apEnabled)
                _recoveryDb.recordNeighbor(extTelemetry.nodeId, rssi, snr, millis());
            // Energy policy: at CONSERVE only alarm frames may be forwarded.
            if (energy == PowerManager::EnergyLevel::CONSERVE && !isAlarmFrame(extTelemetry))
            {
                Serial.println("[Mesh Router] CONSERVE: normal traffic not forwarded.");
                continue;
            }

            // Apply randomized backoff to prevent collision storms during
            // simultaneous flooding rebroadcasts (100ms - 500ms)
            uint32_t backoffMs = 100 + (millis() % 400);
            Serial.print("[Mesh Router] Packet is unique. Forwarding in ");
            Serial.print(backoffMs);
            Serial.println(" ms...");
            delay(backoffMs);

            if (_loraMgr.transmitRaw(forwardPayload))
            {
                Serial.println("[Mesh Router] Forwarded successfully.");
            }
            else
            {
                Serial.println("[Mesh Router] ERROR: Forward transmission failed.");
            }
        }
        else
        {
            Serial.println("[Mesh Router] Packet discarded (duplicate, malformed, or max hops reached).");
        }
        Serial.println("==================================================");
    }
}

bool TelemetryManager::isAlarmFrame(const TelemetryData &t) const
{
    const NodeConfig &cfg = _configMgr.getConfig();
    return (t.waterLevelMm >= cfg.waterAlarmThresholdMm) || (t.tiltAngleDeg >= 30.0f);
}

void TelemetryManager::collectAndSend(bool forceTx)
{
    const NodeConfig &cfg = _configMgr.getConfig();
    PowerManager::EnergyLevel energy = _powerMgr.getEnergyLevel();

    Serial.println("[TelemetryManager] Running scheduled data collection...");

    // Ensure sensor power rails are enabled
    _powerMgr.setPeripheralPower(true);

    // Read JSN-SR04T and MPU6050. Failures surface as fault flags, never as
    // silently fabricated "dry river" data (G4).
    bool sensorOk = _sensorMgr.readSensors();
    uint32_t waterLevel = _sensorMgr.getWaterLevelMm();
    float tilt = _sensorMgr.getTiltAngleDeg();

    // Alarm triggers: water / tilt / tamper / geofence breach
    const bool assetAlarm = _apEnabled && (_tamperMgr.isAlarmed() || _geofenceMgr.isBreached());
    bool shouldAlarm = (waterLevel >= cfg.waterAlarmThresholdMm) || (tilt >= 30.0f) || assetAlarm;

    if (shouldAlarm != _isAlarmState)
    {
        _isAlarmState = shouldAlarm;
        _configMgr.setAlarmLatch(_isAlarmState); // persist across deep sleep/reset
        Serial.print("[TelemetryManager] Alarm state ");
        Serial.println(_isAlarmState ? "ENTERED." : "CLEARED.");
    }

    // Collect Telemetry data with explicit health state
    TelemetryData data;
    data.nodeId = cfg.nodeId;
    data.waterLevelMm = waterLevel;
    data.batteryPercentage = _powerMgr.getBatteryPercentage();
    data.temperature = _sensorMgr.getTemperature();
    data.tiltAngleDeg = tilt;
    data.timestamp = millis() / 1000; // Uptime timestamp in seconds

    data.faultFlags = _sensorMgr.getFaultFlags();
    if (!_radioOk)
        data.faultFlags |= FAULT_RADIO;
    if (energy == PowerManager::EnergyLevel::CRITICAL ||
        energy == PowerManager::EnergyLevel::BROWNOUT_GUARD)
    {
        data.faultFlags |= FAULT_LOW_BATTERY;
    }
    if (_apEnabled)
    {
        if (_tamperMgr.isAlarmed())
            data.faultFlags |= FAULT_TAMPER;
        if (_geofenceMgr.isBreached())
            data.faultFlags |= FAULT_GEOFENCE;
        data.tamperFlags = _tamperMgr.flags();
        data.geoZone = (uint8_t)_geofenceMgr.zone();
    }
    data.solarMv = (uint16_t)(_powerMgr.getSolarVoltage() * 1000.0f);
    data.charging = _powerMgr.isCharging();

    // G16/G17 stage + environment. 0 + FAULT_PROBE / FAULT_BARO when absent,
    // so a gateway can distinguish "not measured" from a real zero stage.
    data.stageMm = _sensorMgr.getStageMm();
    data.baroPa = (uint32_t)_sensorMgr.getBaroPa();
    data.humidityPct = (uint16_t)_sensorMgr.getHumidityPct();

    if (!sensorOk)
    {
        Serial.println("[TelemetryManager] SENSOR_ERROR: transmitting fault-flagged telemetry (not fabricated data).");
    }

    // Print telemetry to serial gateway interface
    String localTelemetryJson;
    if (PacketManager::serializeTelemetry(data, localTelemetryJson))
    {
        Serial.print("[Serial Gateway JSON] ");
        Serial.println(localTelemetryJson);
    }

    // Broadcast via LoRa Mesh (energy-gated: no TX below CONSERVE; the final
    // CRITICAL packet is the single permitted exception).
    const bool txAllowed = PowerManager::canTransmit(energy) ||
                           (forceTx && energy == PowerManager::EnergyLevel::CRITICAL);
    if (!txAllowed)
    {
        Serial.println("[TelemetryManager] ENERGY: transmission skipped (level below CONSERVE).");
        _powerMgr.setPeripheralPower(false);
        return;
    }

    // Gateway role: originate ROUTE_ADVs every 10 min (simulator
    // ROUTE_ADV_PERIOD_MS); routers learn routes and rebroadcast.
    if (cfg.gatewayRole && cfg.fadcrRouting && _radioOk && (millis() - _lastAdvMs >= LoRaManager::ROUTE_ADV_PERIOD_MS))
    {
        if (_loraMgr.sendRouteAdv())
            _lastAdvMs = millis();
    }

    if (_radioOk && _loraMgr.sendTelemetryMesh(data))
    {
        Serial.println("[TelemetryManager] Broadcast successful.");
        _txRetryCount = 0;
        if (_apEnabled)
            _recoveryDb.noteTx(millis());
    }
    else if (_radioOk)
    {
        Serial.println("[TelemetryManager] ERROR: Broadcast failed; scheduling in-window retry.");
        _lastTelemetry = data;
        _txRetryPending = true;
        _txRetryAtMs = millis() + TX_RETRY_DELAY_MS;
    }
    else
    {
        Serial.println("[TelemetryManager] Radio unavailable; frame not transmitted (fault-flagged).");
    }

    _powerMgr.setPeripheralPower(false);
}

void TelemetryManager::processSerialInput()
{
#if defined(TARGET_ESP32)
    while (Serial.available() > 0)
    {
        char c = (char)Serial.read();
        if (c == '\n')
        {
            if (_serialLine.length() > 0)
                applySerialCommand(_serialLine);
            _serialLine = "";
        }
        else if (c != '\r' && _serialLine.length() < 63)
        {
            _serialLine += c;
        }
    }
#endif
}

void TelemetryManager::applySerialCommand(const String &line)
{
#if defined(TARGET_ESP32)
    // Command-only keywords
    String upper = line;
    upper.toUpperCase();
    if (upper == "STATUS")
    {
        printConfigStatus();
        return;
    }
    if (upper == "SAVE")
    {
        _configMgr.updateConfig(_configMgr.getConfig());
        Serial.println("[Provisioning] Config persisted to NVS.");
        return;
    }
    if (upper == "RESET")
    {
        _configMgr.resetToDefaults();
        _configMgr.updateConfig(_configMgr.getConfig());
        Serial.println("[Provisioning] Config reset to defaults and persisted.");
        return;
    }

    int idx = line.indexOf('=');
    if (idx <= 0)
    {
        Serial.println("[Provisioning] Unknown command: " + line);
        return;
    }
    String key = line.substring(0, idx);
    String val = line.substring(idx + 1);
    key.toUpperCase();

    bool ok = false;
    if (key == "NODE")
        ok = _configMgr.setNodeId(val.c_str());
    else if (key == "FREQ")
        ok = _configMgr.setFrequency(val.toFloat());
    else if (key == "TX")
        ok = _configMgr.setTxIntervalMs((uint32_t)val.toInt());
    else if (key == "ALARM")
        ok = _configMgr.setAlarmIntervalMs((uint32_t)val.toInt());
    else if (key == "THRESH")
        ok = _configMgr.setWaterThresholdMm((uint32_t)val.toInt());
    else if (key == "PWR")
        ok = _configMgr.setTxPower((int8_t)val.toInt());
    else if (key == "SF")
        ok = _configMgr.setSpreadingFactor((uint8_t)val.toInt());
    else if (key == "SIM")
        ok = _configMgr.setSimulatedMode(val == "1" || val == "TRUE" || val == "ON");
    else if (key == "AP")
        ok = _configMgr.setAssetProtection(val == "1" || val == "TRUE" || val == "ON");
    else if (key == "ENC")
        ok = _configMgr.setEnclosureSwitchFitted(val == "1" || val == "TRUE" || val == "ON");
    else if (key == "FAD")
        ok = _configMgr.setFadcrRouting(val == "1" || val == "TRUE" || val == "ON");
    else if (key == "GW")
        ok = _configMgr.setGatewayRole(val == "1" || val == "TRUE" || val == "ON");
    else if (key == "AD")
        ok = _configMgr.setLinkAdapt(val == "1" || val == "TRUE" || val == "ON");
    else if (key == "ASF")
        ok = _configMgr.setAdaptiveSf(val == "1" || val == "TRUE" || val == "ON");
    else if (key == "SEC")
        ok = _configMgr.setSecurityEnabled(val == "1" || val == "TRUE" || val == "ON");
    else if (key == "NET")
    {
        const uint32_t net = (uint32_t)strtoul(val.c_str(), nullptr, 0);
        ok = _configMgr.setSecurityNetId(net);
    }
    else if (key == "KEY")
    {
        ok = _configMgr.setSecurityKeyHex(val.c_str());
        if (ok)
        {
            // Apply immediately: re-key the live security manager.
            uint8_t k[MeshSecurityManager::KEY_LEN];
            _configMgr.getSecurityKey(k);
            _loraMgr.configureSecurity(_configMgr.getConfig().securityEnabled, k,
                                       _configMgr.getConfig().securityNetId);
            Serial.println("[Provisioning] Security key updated and applied.");
        }
    }
    else if (key == "RAD")
        ok = _configMgr.setGeofenceRadiusM((uint32_t)val.toInt());
    else if (key == "POS")
    {
        double la = 0.0, lo = 0.0;
        ok = (sscanf(val.c_str(), "%lf,%lf", &la, &lo) == 2) &&
             _configMgr.setDeployment(la, lo);
    }
    else if (key == "RECOVER")
    {
        applyRecoveryCommand(val == "0" ? "BEACON_OFF" : "RECOVER", millis());
        ok = true;
    }
    else if (key == "REARM")
    {
        applyRecoveryCommand("REARM", millis());
        ok = true;
    }
    else
    {
        Serial.println("[Provisioning] Unknown key: " + key);
        return;
    }

    Serial.print("[Provisioning] ");
    Serial.print(key);
    Serial.print("=");
    Serial.println(ok ? val : "(REJECTED)");
#endif
}

// ---------------------------------------------------------------------------
// Asset-protection integration
// ---------------------------------------------------------------------------

bool TelemetryManager::readEnclosureSwitch() const
{
#if defined(TARGET_ESP32)
    // LOW = lid closed (input pull-up). Only sampled when the switch is fitted.
    if (HAL::ENCLOSURE_SWITCH < 0)
        return true; // pin not assigned in V1 hardware
    return digitalRead(HAL::ENCLOSURE_SWITCH) == LOW;
#else
    return true; // native: assume lid closed
#endif
}

void TelemetryManager::feedAssetProtection(uint32_t nowMs)
{
    const NodeConfig &cfg = _configMgr.getConfig();
    const bool lidClosed = cfg.enclosureSwitchFitted ? readEnclosureSwitch() : true;
    _tamperMgr.feedEnclosureSwitch(lidClosed, nowMs);
    _tamperMgr.feedMotion(_sensorMgr.getMotionMagnitudeG(),
                          _sensorMgr.getTiltAngleDeg(), nowMs);
    _recoveryMgr.tick(nowMs);
}

void TelemetryManager::checkGeofence(uint32_t nowMs)
{
    if (nowMs - _lastGeoCheckMs < GEOFENCE_CHECK_MS)
        return;
    _lastGeoCheckMs = nowMs;

    geo::Location pos;
    gps::FixQuality fix;
    if (_gpsAvailable && _gps.poll(pos, fix, nowMs))
    {
        _recoveryDb.recordGpsFix(pos, fix, nowMs);
    }
    else if (_gpsAvailable)
    {
        _gps.lastFix(pos, fix);
    }
    // Without a fix, feedPosition(INVALID) yields UNKNOWN and never a false
    // breach; a latched breach is preserved until operator re-arm.
    _geofenceMgr.feedPosition(pos);
}

void TelemetryManager::handleCommand(const CommandPacket &cmd)
{
    const NodeConfig &cfg = _configMgr.getConfig();
    if (cmd.nodeId != cfg.nodeId && cmd.nodeId != "*")
        return;
    Serial.print("[AssetProtection] Command received: ");
    Serial.println(cmd.cmd.c_str());
    applyRecoveryCommand(cmd.cmd, millis());
}

void TelemetryManager::applyRecoveryCommand(const std::string &cmd, uint32_t nowMs)
{
    if (cmd == "RECOVER" || cmd == "BEACON")
    {
        const PowerManager::EnergyLevel e = _powerMgr.getEnergyLevel();
        const bool healthy = (e == PowerManager::EnergyLevel::HEALTHY);
        const ap::RecoveryManager::Mode mode = healthy
                                                   ? ap::RecoveryManager::Mode::LED_BUZZER
                                                   : ap::RecoveryManager::Mode::LED;
        if (_recoveryMgr.activate(mode, 900000,
                                  healthy ? ap::RecoveryManager::EnergyGate::HEALTHY_ONLY
                                          : ap::RecoveryManager::EnergyGate::CONSERVE_OK,
                                  nowMs))
        {
            Serial.println(healthy
                               ? "[AssetProtection] Beacon ON: LED + buzzer (15 min)."
                               : "[AssetProtection] Beacon ON: LED only, energy-conserving (15 min).");
        }
        else
        {
            Serial.println("[AssetProtection] Beacon activation rejected by energy policy.");
        }
    }
    else if (cmd == "BEACON_OFF" || cmd == "RECOVER_OFF")
    {
        _recoveryMgr.deactivate();
        Serial.println("[AssetProtection] Beacon OFF.");
    }
    else if (cmd == "REARM")
    {
        _tamperMgr.clearFlags();
        _geofenceMgr.clearBreach();
        _configMgr.setAssetFlags(0);
        Serial.println("[AssetProtection] Tamper/geofence latches cleared (operator re-arm).");
    }
    else
    {
        Serial.println("[AssetProtection] Unknown command ignored.");
    }
}

void TelemetryManager::persistAssetState(uint32_t nowMs)
{
    if (nowMs - _lastAssetFlagsSaveMs < ASSET_FLAGS_SAVE_MS)
        return;
    _lastAssetFlagsSaveMs = nowMs;

    uint8_t flags = _tamperMgr.flags() & 0x0F;
    if (_geofenceMgr.isBreached())
        flags |= 0x10;
    if (flags != _configMgr.getAssetFlags())
        _configMgr.setAssetFlags(flags);

    if (nowMs - _lastRecoveryDbPersistMs >= RECOVERY_DB_PERSIST_MS)
    {
        _lastRecoveryDbPersistMs = nowMs;
        _recoveryDb.persist();
    }
}

void TelemetryManager::sendEmergencySave(uint32_t nowMs)
{
    ap::EmergencySaveState save;
    if (_gpsAvailable)
    {
        _gps.lastFix(save.lastPosition, save.lastFix);
    }
    save.saveEpochS = nowMs / 1000;
    save.faultSummary = _sensorMgr.getFaultFlags() | FAULT_LOW_BATTERY;
    if (!_radioOk)
        save.faultSummary |= FAULT_RADIO;
    if (_tamperMgr.isAlarmed())
        save.faultSummary |= FAULT_TAMPER;
    if (_geofenceMgr.isBreached())
        save.faultSummary |= FAULT_GEOFENCE;
    save.tamperSummary = _tamperMgr.flags();
    save.valid = true;
    _batteryRecovery.saveEmergencyState(save);
    _recoveryDb.persist();
    Serial.println("[AssetProtection] Emergency save state persisted.");
}

void TelemetryManager::printConfigStatus()
{
#if defined(TARGET_ESP32)
    const NodeConfig &cfg = _configMgr.getConfig();
    Serial.println("--- NODE STATUS ---");
    Serial.print("node=");
    Serial.println(cfg.nodeId.c_str());
    Serial.print("freq=");
    Serial.println(cfg.loraFrequency);
    Serial.print("sf=");
    Serial.println((int)cfg.loraSpreadingFactor);
    Serial.print("pwr=");
    Serial.println((int)cfg.loraTxPower);
    Serial.print("tx=");
    Serial.println(cfg.txIntervalMs);
    Serial.print("alarm=");
    Serial.println(cfg.alarmIntervalMs);
    Serial.print("thresh=");
    Serial.println(cfg.waterAlarmThresholdMm);
    Serial.print("sim=");
    Serial.println(cfg.simulatedMode ? 1 : 0);
    Serial.print("alarmActive=");
    Serial.println(_isAlarmState ? 1 : 0);
    Serial.print("radioOk=");
    Serial.println(_radioOk ? 1 : 0);
    Serial.print("batteryV=");
    Serial.println(_powerMgr.getBatteryVoltage());
    Serial.print("batteryPct=");
    Serial.println((int)_powerMgr.getBatteryPercentage());
    Serial.print("energy=");
    Serial.println((int)_powerMgr.getEnergyLevel());
    Serial.print("fadcr=");
    Serial.println(cfg.fadcrRouting ? 1 : 0);
    Serial.print("gateway=");
    Serial.println(cfg.gatewayRole ? 1 : 0);
    Serial.print("sec=");
    Serial.println(cfg.securityEnabled ? 1 : 0);
    Serial.print("net=");
    Serial.println(cfg.securityNetId);
    Serial.print("key=");
    Serial.println(_configMgr.hasProvisionedKey() ? "provisioned" : "DEV-DEFAULT");
    Serial.print("secAuthFails=");
    Serial.println((unsigned long)_loraMgr.security().authFailures());
    Serial.print("secReplayRej=");
    Serial.println((unsigned long)_loraMgr.security().replayRejects());
    Serial.println("---");
#endif
}
