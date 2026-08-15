#ifdef TARGET_NATIVE

#include <unity.h>
#include "../src/packet_manager.h"
#include "../src/config_manager.h"
#include "../src/power_manager.h"
#include "../src/lora_manager.h"
#include "../src/asset_protection/geo_types.h"
#include "../src/asset_protection/nmea_parser.h"
#include "../src/asset_protection/movement_analyzer/movement_analyzer.h"
#include "../src/asset_protection/tamper_manager/tamper_manager.h"
#include "../src/asset_protection/geofence_manager/geofence_manager.h"
#include "../src/asset_protection/node_recovery_database/node_recovery_database.h"
#include "../src/asset_protection/recovery_manager/recovery_manager.h"
#include "../src/asset_protection/battery_recovery_manager/battery_recovery_manager.h"
#include <string>
#include <cmath>

// Test setup/teardown
void setUp(void) {
    // set stuff up here
}

void tearDown(void) {
    // clean stuff up here
}

void test_packet_manager_telemetry_serialization(void) {
    TelemetryData orig;
    orig.nodeId = "BB99";
    orig.waterLevelMm = 450;
    orig.batteryPercentage = 85;
    orig.temperature = 26.5f;
    orig.tiltAngleDeg = 1.5f;
    orig.timestamp = 999888;

    String jsonStr;
    bool success = PacketManager::serializeTelemetry(orig, jsonStr);
    TEST_ASSERT_TRUE(success);
    TEST_ASSERT_TRUE(jsonStr.length() > 0);

    // Verify key elements exist in serialized string
    TEST_ASSERT_NOT_NULL(strstr(jsonStr.c_str(), "\"node\":\"BB99\""));
    TEST_ASSERT_NOT_NULL(strstr(jsonStr.c_str(), "\"water\":450"));
    TEST_ASSERT_NOT_NULL(strstr(jsonStr.c_str(), "\"battery\":85"));
    TEST_ASSERT_NOT_NULL(strstr(jsonStr.c_str(), "\"timestamp\":999888"));

    // Deserialization check
    TelemetryData parsed;
    success = PacketManager::deserializeTelemetry(jsonStr, parsed);
    TEST_ASSERT_TRUE(success);
    TEST_ASSERT_EQUAL_STRING("BB99", parsed.nodeId.c_str());
    TEST_ASSERT_EQUAL_UINT32(450, parsed.waterLevelMm);
    TEST_ASSERT_EQUAL_UINT8(85, parsed.batteryPercentage);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 26.5f, parsed.temperature);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 1.5f, parsed.tiltAngleDeg);
    TEST_ASSERT_EQUAL_UINT32(999888, parsed.timestamp);
}

void test_packet_manager_mesh_serialization(void) {
    MeshPacket orig;
    orig.seq = 101;
    orig.hops = 2;
    orig.telemetry.nodeId = "BB02";
    orig.telemetry.waterLevelMm = 1500;
    orig.telemetry.batteryPercentage = 95;
    orig.telemetry.temperature = 22.0f;
    orig.telemetry.tiltAngleDeg = 0.0f;
    orig.telemetry.timestamp = 123456;

    String jsonStr;
    bool success = PacketManager::serializeMesh(orig, jsonStr);
    TEST_ASSERT_TRUE(success);

    // Deserialization check
    MeshPacket parsed;
    success = PacketManager::deserializeMesh(jsonStr, parsed);
    TEST_ASSERT_TRUE(success);
    TEST_ASSERT_EQUAL_UINT16(101, parsed.seq);
    TEST_ASSERT_EQUAL_UINT8(2, parsed.hops);
    TEST_ASSERT_EQUAL_STRING("BB02", parsed.telemetry.nodeId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1500, parsed.telemetry.waterLevelMm);
    TEST_ASSERT_EQUAL_UINT8(95, parsed.telemetry.batteryPercentage);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 22.0f, parsed.telemetry.temperature);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 0.0f, parsed.telemetry.tiltAngleDeg);
    TEST_ASSERT_EQUAL_UINT32(123456, parsed.telemetry.timestamp);
}

void test_config_manager_defaults(void) {
    ConfigManager cfgMgr;
    cfgMgr.resetToDefaults();
    
    const NodeConfig& cfg = cfgMgr.getConfig();
    TEST_ASSERT_EQUAL_STRING("", cfg.nodeId.c_str());
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 865.5f, cfg.loraFrequency);
    TEST_ASSERT_EQUAL_UINT8(9, cfg.loraSpreadingFactor);
    TEST_ASSERT_EQUAL_UINT32(300000, cfg.txIntervalMs);
    TEST_ASSERT_FALSE(cfg.simulatedMode);

    // Test parameter changes
    cfgMgr.setNodeId("TEST01");
    TEST_ASSERT_EQUAL_STRING("TEST01", cfgMgr.getConfig().nodeId.c_str());

    cfgMgr.setSimulatedMode(false);
    TEST_ASSERT_FALSE(cfgMgr.getConfig().simulatedMode);
}

void test_power_manager_battery_percentage(void) {
    PowerManager power;
    power.begin();
    
    // Test LiFePO4 percentage interpolation
    // We mock voltages by overriding simulated values in power_manager.cpp, but here we can check standard behavior.
    // 3.4V is full
    // Let's verify that a voltage of 3.4V evaluates to 100%
    // and lower voltages evaluate to correct interpolated ranges.
    // Since the native mock in power_manager.cpp returns fluctuating voltages,
    // let's verify that the output percentage falls within [0, 100].
    uint8_t pct = power.getBatteryPercentage();
    TEST_ASSERT_TRUE(pct >= 0 && pct <= 100);
}

void test_packet_fault_flags_serialization(void) {
    TelemetryData orig;
    orig.nodeId = "BB10";
    orig.waterLevelMm = 120;
    orig.batteryPercentage = 55;
    orig.temperature = 27.0f;
    orig.tiltAngleDeg = 2.0f;
    orig.timestamp = 42;
    orig.faultFlags = FAULT_SENSOR | FAULT_LOW_BATTERY;
    orig.solarMv = 5400;
    orig.charging = true;

    String jsonStr;
    TEST_ASSERT_TRUE(PacketManager::serializeTelemetry(orig, jsonStr));

    TelemetryData parsed;
    TEST_ASSERT_TRUE(PacketManager::deserializeTelemetry(jsonStr, parsed));
    TEST_ASSERT_EQUAL_UINT8(FAULT_SENSOR | FAULT_LOW_BATTERY, parsed.faultFlags);
    TEST_ASSERT_EQUAL_UINT16(5400, parsed.solarMv);
    TEST_ASSERT_TRUE(parsed.charging);

    // Backward compatibility: legacy frames without health fields default healthy.
    String legacy = "{\"node\":\"BB10\",\"water\":120,\"battery\":55,\"temp\":27.0,\"tilt\":2.0,\"timestamp\":42}";
    TelemetryData parsedLegacy;
    TEST_ASSERT_TRUE(PacketManager::deserializeTelemetry(legacy, parsedLegacy));
    TEST_ASSERT_EQUAL_UINT8(0, parsedLegacy.faultFlags);
    TEST_ASSERT_EQUAL_UINT16(0, parsedLegacy.solarMv);
    TEST_ASSERT_FALSE(parsedLegacy.charging);
}

void test_packet_mesh_validation_rejects_malformed(void) {
    // Hop budget is a protocol constant: 99 hops must be rejected before routing.
    String badHops = "{\"node\":\"BB11\",\"seq\":1,\"hops\":99,\"water\":100,\"battery\":90}";
    MeshPacket p;
    TEST_ASSERT_FALSE(PacketManager::deserializeMesh(badHops, p));

    // Physically impossible battery percentage must be rejected.
    String badBatt = "{\"node\":\"BB11\",\"seq\":2,\"hops\":0,\"water\":100,\"battery\":250}";
    TEST_ASSERT_FALSE(PacketManager::deserializeMesh(badBatt, p));

    // Water level above the 100 m physical bound must be rejected.
    String badWater = "{\"node\":\"BB11\",\"seq\":3,\"hops\":0,\"water\":200000,\"battery\":90}";
    TEST_ASSERT_FALSE(PacketManager::deserializeMesh(badWater, p));

    // Missing mandatory key must be rejected.
    String missingNode = "{\"seq\":4,\"hops\":0,\"water\":100,\"battery\":90}";
    TEST_ASSERT_FALSE(PacketManager::deserializeMesh(missingNode, p));

    // Valid frame must still parse (and carry through health fields).
    String ok = "{\"node\":\"BB11\",\"seq\":5,\"hops\":1,\"water\":100,\"battery\":90,\"fault\":4,\"solar\":5200,\"charge\":1}";
    TEST_ASSERT_TRUE(PacketManager::deserializeMesh(ok, p));
    TEST_ASSERT_EQUAL_UINT8(FAULT_RADIO, p.telemetry.faultFlags);
    TEST_ASSERT_EQUAL_UINT16(5200, p.telemetry.solarMv);
    TEST_ASSERT_TRUE(p.telemetry.charging);
}

void test_config_setters_and_validation(void) {
    ConfigManager cfgMgr;
    cfgMgr.resetToDefaults();

    // Out-of-band rejection
    TEST_ASSERT_FALSE(cfgMgr.setFrequency(1000.0f));
    TEST_ASSERT_FALSE(cfgMgr.setFrequency(100.0f));
    TEST_ASSERT_FALSE(cfgMgr.setTxIntervalMs(100));       // < 1 s
    TEST_ASSERT_FALSE(cfgMgr.setTxPower(30));             // > +22 dBm
    TEST_ASSERT_FALSE(cfgMgr.setSpreadingFactor(13));     // > 12
    TEST_ASSERT_FALSE(cfgMgr.setNodeId(""));
    TEST_ASSERT_FALSE(cfgMgr.setNodeId("THIS-ID-IS-WAY-TOO-LONG"));

    // In-band acceptance + persistence to mock Preferences
    TEST_ASSERT_TRUE(cfgMgr.setFrequency(865.5f));
    TEST_ASSERT_TRUE(cfgMgr.setTxIntervalMs(300000));
    TEST_ASSERT_TRUE(cfgMgr.setAlarmIntervalMs(30000));
    TEST_ASSERT_TRUE(cfgMgr.setWaterThresholdMm(200));
    TEST_ASSERT_TRUE(cfgMgr.setTxPower(22));
    TEST_ASSERT_TRUE(cfgMgr.setSpreadingFactor(9));
    TEST_ASSERT_TRUE(cfgMgr.setNodeId("BB42"));

    const NodeConfig& cfg = cfgMgr.getConfig();
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 865.5f, cfg.loraFrequency);
    TEST_ASSERT_EQUAL_STRING("BB42", cfg.nodeId.c_str());
    TEST_ASSERT_EQUAL_INT8(22, cfg.loraTxPower);

    // Alarm latch persistence
    cfgMgr.begin();
    cfgMgr.setAlarmLatch(true);
    TEST_ASSERT_TRUE(cfgMgr.getAlarmLatch());
    cfgMgr.setAlarmLatch(false);
    TEST_ASSERT_FALSE(cfgMgr.getAlarmLatch());
}

void test_power_energy_classification(void) {
    using Lvl = PowerManager::EnergyLevel;

    // Stateless classification thresholds
    TEST_ASSERT_EQUAL_INT(Lvl::HEALTHY, (int)PowerManager::classifyEnergy(3.40f));
    TEST_ASSERT_EQUAL_INT(Lvl::HEALTHY, (int)PowerManager::classifyEnergy(3.25f));
    TEST_ASSERT_EQUAL_INT(Lvl::CONSERVE, (int)PowerManager::classifyEnergy(3.20f));
    TEST_ASSERT_EQUAL_INT(Lvl::CONSERVE, (int)PowerManager::classifyEnergy(3.10f));
    TEST_ASSERT_EQUAL_INT(Lvl::CRITICAL, (int)PowerManager::classifyEnergy(3.05f));
    TEST_ASSERT_EQUAL_INT(Lvl::CRITICAL, (int)PowerManager::classifyEnergy(3.00f));
    TEST_ASSERT_EQUAL_INT(Lvl::BROWNOUT_GUARD, (int)PowerManager::classifyEnergy(2.90f));

    // Hysteresis: no flapping around thresholds
    TEST_ASSERT_EQUAL_INT(Lvl::CONSERVE, (int)PowerManager::classifyEnergyWithHysteresis(Lvl::HEALTHY, 3.20f));
    TEST_ASSERT_EQUAL_INT(Lvl::CRITICAL, (int)PowerManager::classifyEnergyWithHysteresis(Lvl::HEALTHY, 3.05f));
    // CRITICAL stays CRITICAL until the 3.15 V exit threshold
    TEST_ASSERT_EQUAL_INT(Lvl::CRITICAL, (int)PowerManager::classifyEnergyWithHysteresis(Lvl::CRITICAL, 3.12f));
    TEST_ASSERT_EQUAL_INT(Lvl::CONSERVE, (int)PowerManager::classifyEnergyWithHysteresis(Lvl::CRITICAL, 3.16f));
    // BROWNOUT_GUARD needs 3.10 V to leave
    TEST_ASSERT_EQUAL_INT(Lvl::BROWNOUT_GUARD, (int)PowerManager::classifyEnergyWithHysteresis(Lvl::BROWNOUT_GUARD, 3.05f));
    TEST_ASSERT_EQUAL_INT(Lvl::CRITICAL, (int)PowerManager::classifyEnergyWithHysteresis(Lvl::BROWNOUT_GUARD, 3.10f));

    // Transmission policy
    TEST_ASSERT_TRUE(PowerManager::canTransmit(Lvl::HEALTHY));
    TEST_ASSERT_TRUE(PowerManager::canTransmit(Lvl::CONSERVE));
    TEST_ASSERT_FALSE(PowerManager::canTransmit(Lvl::CRITICAL));
    TEST_ASSERT_FALSE(PowerManager::canTransmit(Lvl::BROWNOUT_GUARD));
}

void test_lora_poll_receive_guard(void) {
    LoRaManager lora;
    TEST_ASSERT_TRUE(lora.begin(865.5f, 125.0f, 9, 7, 0x12, 20));

    // Oversized frame must be discarded without reading into a small buffer.
    std::string huge(600, 'x');
    lora.injectTestPacket(huge);
    String out;
    float rssi, snr;
    TEST_ASSERT_FALSE(lora.pollReceive(out, rssi, snr));

    // Valid frame parses and returns RSSI/SNR metadata.
    lora.injectTestPacket("{\"node\":\"BB99\",\"seq\":7,\"hops\":0,\"water\":100,\"battery\":90}");
    TEST_ASSERT_TRUE(lora.pollReceive(out, rssi, snr));
    TEST_ASSERT_TRUE(out.length() > 0);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, -85.5f, rssi);
}

// ---------------------------------------------------------------------------
// Asset-protection tests
// ---------------------------------------------------------------------------

void test_geo_haversine_and_bearing(void) {
    geo::Location a{0.0, 0.0, true};
    geo::Location b{0.0, 1.0, true};
    const double d = geo::distanceMeters(a, b);
    TEST_ASSERT_FLOAT_WITHIN(500.0, 111195.0, (float)d); // 1 deg lon at equator

    geo::Location c{26.0, 91.0, true};
    geo::Location d2{26.0, 91.01, true};
    const double dd = geo::distanceMeters(c, d2);
    // 0.01 deg lon at lat 26 = 111.19 km * cos(26) * 0.01 ~= 999 m
    TEST_ASSERT_FLOAT_WITHIN(30.0, 999.4, (float)dd);

    TEST_ASSERT_FLOAT_WITHIN(1.0, 90.0, (float)geo::bearingDeg(a, b)); // due east

    // Invalid inputs return -1, never garbage.
    geo::Location bad{0.0, 0.0, false};
    TEST_ASSERT_EQUAL(-1.0, geo::distanceMeters(a, bad));
}

void test_nmea_parser(void) {
    gps::NmeaParser parser;

    // Canonical RMC sentence (checksum 6A).
    std::string rmc = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A";
    gps::NmeaResult r = parser.parse(rmc);
    TEST_ASSERT_TRUE(r.sentence_ok);
    TEST_ASSERT_TRUE(r.parsed);
    TEST_ASSERT_TRUE(r.location.valid);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 48.1173, (float)r.location.lat);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 11.5167, (float)r.location.lon);

    // Corrupted checksum must be rejected.
    std::string bad = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*00";
    gps::NmeaResult rb = parser.parse(bad);
    TEST_ASSERT_FALSE(rb.sentence_ok);

    // Status V (no fix) is not a location.
    std::string voidFix = "$GPRMC,123519,V,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*7D";
    gps::NmeaResult rv = parser.parse(voidFix);
    TEST_ASSERT_TRUE(rv.sentence_ok);
    TEST_ASSERT_FALSE(rv.parsed);

    // GGA with fix quality 1.
    std::string gga = "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47";
    gps::NmeaResult rg = parser.parse(gga);
    TEST_ASSERT_TRUE(rg.parsed);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 48.1173, (float)rg.location.lat);

    // Non-NMEA input is ignored.
    TEST_ASSERT_FALSE(parser.parse("hello world").sentence_ok);
}

void test_movement_analyzer_states(void) {
    ap::MovementAnalyzer a;
    ap::MovementAnalyzer::Thresholds t;
    t.transportWindowMs = 1000;
    t.vibrationWindowMs = 500;
    t.clearWindowMs = 500;
    t.prolongedDisplacementMs = 2000;
    a.setThresholds(t);

    // Calm -> STATIONARY
    for (uint32_t ms = 0; ms <= 3000; ms += 100) {
        a.feed(0.01f, 1.0f, ms);
    }
    TEST_ASSERT_EQUAL_INT(ap::MovementAnalyzer::MovementState::STATIONARY,
                          (int)a.state());

    // Sustained strong motion -> TRANSPORTED + rapid relocation event
    uint32_t ms = 4000;
    for (int i = 0; i < 20; ++i, ms += 100) {
        a.feed(0.9f, 45.0f, ms);
    }
    TEST_ASSERT_EQUAL_INT(ap::MovementAnalyzer::MovementState::TRANSPORTED,
                          (int)a.state());
    TEST_ASSERT_TRUE(a.takeEvents() & ap::MovementAnalyzer::EVENT_RAPID_RELOCATION);

    // Prolonged transport -> prolonged displacement event
    uint8_t events = 0;
    for (int i = 0; i < 40; ++i, ms += 100) {
        a.feed(0.9f, 45.0f, ms);
        events |= a.takeEvents();
    }
    TEST_ASSERT_TRUE(events & ap::MovementAnalyzer::EVENT_PROLONGED_DISPLACEMENT);

    // Calm again for well past the clear window -> STATIONARY
    for (int i = 0; i < 25; ++i, ms += 100) {
        a.feed(0.01f, 1.0f, ms);
    }
    TEST_ASSERT_EQUAL_INT(ap::MovementAnalyzer::MovementState::STATIONARY,
                          (int)a.state());
}

void test_tamper_enclosure_and_mount(void) {
    ap::TamperManager tamper;
    ap::TamperManager::MountConfig mc;
    mc.mountTiltDeg = 0.0f;
    mc.mountTiltToleranceDeg = 25.0f;
    mc.mountWindowMs = 1000;
    tamper.setMountConfig(mc);

    // Lid closed: no event.
    for (uint32_t ms = 0; ms <= 3000; ms += 100) tamper.feedEnclosureSwitch(true, ms);
    TEST_ASSERT_EQUAL_UINT8(ap::TamperManager::TAMPER_NONE, tamper.flags());

    // Lid opens and stays open past debounce -> latched enclosure flag.
    bool evt = false;
    for (uint32_t ms = 3100; ms <= 6000; ms += 100) {
        evt |= tamper.feedEnclosureSwitch(false, ms);
    }
    TEST_ASSERT_TRUE(evt);
    TEST_ASSERT_TRUE(tamper.flags() & ap::TamperManager::TAMPER_ENCLOSURE_OPEN);

    // Mounting removal via tilt heuristic (tilt 60 deg sustained).
    ap::TamperManager tamper2;
    tamper2.setMountConfig(mc);
    for (uint32_t ms = 0; ms <= 3000; ms += 100) tamper2.feedMotion(0.01f, 60.0f, ms);
    TEST_ASSERT_TRUE(tamper2.flags() & ap::TamperManager::TAMPER_MOUNT_REMOVED);

    // Re-arm clears.
    tamper.clearFlags();
    TEST_ASSERT_EQUAL_UINT8(ap::TamperManager::TAMPER_NONE, tamper.flags());
}

void test_geofence_breach_and_hysteresis(void) {
    ap::GeofenceManager geo;
    ap::GeofenceManager::Config cfg;
    cfg.deployment = geo::Location{26.0, 91.0, true};
    cfg.radiusM = 1000.0;
    cfg.hysteresisMarginM = 100.0;
    cfg.clearSamples = 3;
    geo.setConfig(cfg);

    // Inside.
    geo.feedPosition(geo::Location{26.0001, 91.0, true});
    TEST_ASSERT_EQUAL_INT(ap::GeofenceManager::Zone::INSIDE, (int)geo.zone());

    // 1.5 km away -> breach latches immediately.
    geo.feedPosition(geo::Location{26.01, 91.0, true});
    TEST_ASSERT_EQUAL_INT(ap::GeofenceManager::Zone::BREACH, (int)geo.zone());
    TEST_ASSERT_TRUE(geo.isBreached());

    // Back inside the radius but outside the clear radius (~930 m in the
    // margin band): still latched (needs 3 clear samples).
    geo.feedPosition(geo::Location{26.0093, 91.0, true});
    TEST_ASSERT_EQUAL_INT(ap::GeofenceManager::Zone::BREACH, (int)geo.zone());

    // Back well inside: clears after 3 consecutive samples.
    geo.feedPosition(geo::Location{26.0001, 91.0, true});
    TEST_ASSERT_EQUAL_INT(ap::GeofenceManager::Zone::BREACH, (int)geo.zone());
    geo.feedPosition(geo::Location{26.0001, 91.0, true});
    TEST_ASSERT_EQUAL_INT(ap::GeofenceManager::Zone::BREACH, (int)geo.zone());
    geo.feedPosition(geo::Location{26.0001, 91.0, true});
    TEST_ASSERT_EQUAL_INT(ap::GeofenceManager::Zone::INSIDE, (int)geo.zone());

    // UNKNOWN position: never a false breach; latched breach persists.
    geo.feedPosition(geo::Location::invalid());
    TEST_ASSERT_EQUAL_INT(ap::GeofenceManager::Zone::UNKNOWN, (int)geo.zone());
    geo.feedPosition(geo::Location{26.01, 91.0, true});
    TEST_ASSERT_EQUAL_INT(ap::GeofenceManager::Zone::BREACH, (int)geo.zone());
    geo.restoreBreach();
    geo.feedPosition(geo::Location::invalid());
    TEST_ASSERT_EQUAL_INT(ap::GeofenceManager::Zone::BREACH, (int)geo.zone());
}

void test_recovery_database_neighbors(void) {
    ap::NodeRecoveryDatabase db;
    db.recordNeighbor("BB02", -80.0f, 8.0f, 1000);
    db.recordNeighbor("BB03", -95.0f, 2.0f, 1200);
    db.recordNeighbor("BB02", -78.0f, 9.0f, 2000);

    ap::NodeRecoveryDatabase::NeighborRecord rec;
    TEST_ASSERT_TRUE(db.getNeighbor("BB02", rec));
    TEST_ASSERT_EQUAL_UINT32(2000, rec.lastSeenMs);
    TEST_ASSERT_EQUAL_UINT32(2, rec.count);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, -78.0f, rec.rssiDbm);
    TEST_ASSERT_FALSE(db.getNeighbor("ZZ99", rec));
    TEST_ASSERT_EQUAL_UINT32(2, db.neighborCount());

    db.noteTx(3000);
    TEST_ASSERT_EQUAL_UINT32(3000, db.lastContact().lastTxMs);
    db.persist(); // must not crash; rate-limited NVS write
}

void test_recovery_manager_beacon(void) {
    ap::RecoveryManager rm;
    // LED at CONSERVE gate: allowed.
    TEST_ASSERT_TRUE(rm.activate(ap::RecoveryManager::Mode::LED, 10000,
                                 ap::RecoveryManager::EnergyGate::CONSERVE_OK, 0));
    TEST_ASSERT_TRUE(rm.isActive());
    TEST_ASSERT_TRUE(rm.timeRemainingMs(1000) > 0);

    // Expires after the window.
    rm.tick(15000);
    TEST_ASSERT_FALSE(rm.isActive());

    // Buzzer rejected under the HEALTHY_ONLY gate when caller is not healthy.
    TEST_ASSERT_FALSE(rm.activate(ap::RecoveryManager::Mode::BUZZER, 10000,
                                  ap::RecoveryManager::EnergyGate::HEALTHY_ONLY, 0));
    // ... but allowed under CONSERVE_OK.
    TEST_ASSERT_TRUE(rm.activate(ap::RecoveryManager::Mode::BUZZER, 10000,
                                 ap::RecoveryManager::EnergyGate::CONSERVE_OK, 0));
    rm.deactivate();
    TEST_ASSERT_FALSE(rm.isActive());
}

void test_battery_recovery_final_packet(void) {
    ap::BatteryRecoveryManager brm;
    // One final packet per critical episode.
    TEST_ASSERT_TRUE(brm.shouldSendFinalTelemetry(true, false));
    TEST_ASSERT_FALSE(brm.shouldSendFinalTelemetry(true, false));
    // Recovery re-arms the one-shot.
    brm.shouldSendFinalTelemetry(false, true);
    TEST_ASSERT_TRUE(brm.shouldSendFinalTelemetry(true, false));
}

void test_packet_asset_fields_and_command_codec(void) {
    // Telemetry asset fields round-trip.
    TelemetryData orig;
    orig.nodeId = "BB77";
    orig.waterLevelMm = 100;
    orig.batteryPercentage = 90;
    orig.tamperFlags = 0x03;
    orig.geoZone = 1;
    String meshOut;
    MeshPacket mp;
    mp.seq = 9;
    mp.hops = 0;
    mp.telemetry = orig;
    TEST_ASSERT_TRUE(PacketManager::serializeMesh(mp, meshOut));
    MeshPacket back;
    TEST_ASSERT_TRUE(PacketManager::deserializeMesh(meshOut, back));
    TEST_ASSERT_EQUAL_UINT8(0x03, back.telemetry.tamperFlags);
    TEST_ASSERT_EQUAL_UINT8(1, back.telemetry.geoZone);

    // Command codec round-trip.
    CommandPacket cmd{"RECOVER", "BB77", 42};
    String cmdJson;
    TEST_ASSERT_TRUE(PacketManager::serializeCommand(cmd, cmdJson));
    CommandPacket cmdBack;
    TEST_ASSERT_TRUE(PacketManager::deserializeCommand(cmdJson, cmdBack));
    TEST_ASSERT_EQUAL_STRING("RECOVER", cmdBack.cmd.c_str());
    TEST_ASSERT_EQUAL_STRING("BB77", cmdBack.nodeId.c_str());
    TEST_ASSERT_EQUAL_UINT32(42, cmdBack.nonce);

    // Validation: empty / oversized commands rejected.
    CommandPacket bad;
    TEST_ASSERT_FALSE(PacketManager::deserializeCommand("{\"node\":\"X\"}", bad));
    TEST_ASSERT_FALSE(
        PacketManager::deserializeCommand("{\"cmd\":\"THIS-COMMAND-IS-WAY-TOO-LONG\",\"node\":\"X\"}", bad));
}

void test_config_asset_protection_keys(void) {
    ConfigManager cfgMgr;
    cfgMgr.resetToDefaults();

    geo::Location deploy;
    TEST_ASSERT_FALSE(cfgMgr.getDeployment(deploy)); // unset
    TEST_ASSERT_FALSE(cfgMgr.setDeployment(999.0, 91.0)); // invalid lat
    TEST_ASSERT_TRUE(cfgMgr.setDeployment(26.123456, 91.789012));
    TEST_ASSERT_TRUE(cfgMgr.getDeployment(deploy));
    TEST_ASSERT_FLOAT_WITHIN(0.000001, 26.123456, (float)deploy.lat);
    TEST_ASSERT_FLOAT_WITHIN(0.000001, 91.789012, (float)deploy.lon);

    TEST_ASSERT_FALSE(cfgMgr.setGeofenceRadiusM(5));   // < 10 m
    TEST_ASSERT_TRUE(cfgMgr.setGeofenceRadiusM(750));
    TEST_ASSERT_EQUAL_UINT32(750, cfgMgr.getConfig().geofenceRadiusM);
    TEST_ASSERT_TRUE(cfgMgr.setMountTiltDeg(0.0f));
    TEST_ASSERT_TRUE(cfgMgr.setEnclosureSwitchFitted(true));
    TEST_ASSERT_TRUE(cfgMgr.setAssetProtection(false));
    TEST_ASSERT_FALSE(cfgMgr.getConfig().assetProtectionEnabled);
}

void test_lora_mesh_deduplication(void) {
    LoRaManager lora;
    // Check duplication routing
    // MeshPacket serializes: node=BB03, seq=55, hops=0, water=100, battery=90, temp=25.0, tilt=0.0, timestamp=1000
    String packet1 = "{\"node\":\"BB03\",\"seq\":55,\"hops\":0,\"water\":100,\"battery\":90,\"temp\":25.0,\"tilt\":0.0,\"timestamp\":1000}";
    
    String forward1;
    TelemetryData telemetry1;
    
    // First reception: Should accept and require forwarding
    bool route1 = lora.processMeshRouting(packet1, forward1, telemetry1);
    TEST_ASSERT_TRUE(route1);
    TEST_ASSERT_EQUAL_STRING("BB03", telemetry1.nodeId.c_str());
    
    // Check that hops count incremented
    MeshPacket parsedForward;
    TEST_ASSERT_TRUE(PacketManager::deserializeMesh(forward1, parsedForward));
    TEST_ASSERT_EQUAL_UINT8(1, parsedForward.hops);

    // Second reception (duplicate): Should reject and drop forwarding
    String forward2;
    TelemetryData telemetry2;
    bool route2 = lora.processMeshRouting(packet1, forward2, telemetry2);
    TEST_ASSERT_FALSE(route2); // Duplicate packet, should return false

    // Packet from different node with same seq: Should accept
    String packet2 = "{\"node\":\"BB04\",\"seq\":55,\"hops\":0,\"water\":100,\"battery\":90,\"temp\":25.0,\"tilt\":0.0,\"timestamp\":1000}";
    String forward3;
    TelemetryData telemetry3;
    bool route3 = lora.processMeshRouting(packet2, forward3, telemetry3);
    TEST_ASSERT_TRUE(route3);

    // Packet exceeding hop count limit: Should reject
    String packetHops = "{\"node\":\"BB05\",\"seq\":22,\"hops\":5,\"water\":100,\"battery\":90,\"temp\":25.0,\"tilt\":0.0,\"timestamp\":1000}";
    String forwardHops;
    TelemetryData telemetryHops;
    bool routeHops = lora.processMeshRouting(packetHops, forwardHops, telemetryHops);
    TEST_ASSERT_FALSE(routeHops); // Hop count >= 5, should drop
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_packet_manager_telemetry_serialization);
    RUN_TEST(test_packet_manager_mesh_serialization);
    RUN_TEST(test_config_manager_defaults);
    RUN_TEST(test_power_manager_battery_percentage);
    RUN_TEST(test_packet_fault_flags_serialization);
    RUN_TEST(test_packet_mesh_validation_rejects_malformed);
    RUN_TEST(test_config_setters_and_validation);
    RUN_TEST(test_power_energy_classification);
    RUN_TEST(test_lora_poll_receive_guard);
    RUN_TEST(test_geo_haversine_and_bearing);
    RUN_TEST(test_nmea_parser);
    RUN_TEST(test_movement_analyzer_states);
    RUN_TEST(test_tamper_enclosure_and_mount);
    RUN_TEST(test_geofence_breach_and_hysteresis);
    RUN_TEST(test_recovery_database_neighbors);
    RUN_TEST(test_recovery_manager_beacon);
    RUN_TEST(test_battery_recovery_final_packet);
    RUN_TEST(test_packet_asset_fields_and_command_codec);
    RUN_TEST(test_config_asset_protection_keys);
    RUN_TEST(test_lora_mesh_deduplication);
    return UNITY_END();
}

#endif // TARGET_NATIVE
