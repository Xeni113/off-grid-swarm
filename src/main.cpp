#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <LoRa.h>
#include <TinyGPSPlus.h>
#include <ArduinoJson.h>
#include <Adafruit_BMP280.h>
#include <Preferences.h>
#include <math.h>

#include "config.h"
#include "mesh_protocol.h"

TinyGPSPlus      gps;
HardwareSerial   GPSSerial(1);
Adafruit_BMP280  bmp;
Preferences      prefs;
SeenCache        seenCache;

bool    loraReady = false;
bool    bmpReady  = false;
bool    mpuReady  = false;
uint8_t mpuAddr   = 0x68;
uint8_t mpuWhoAmI = 0x00;

uint32_t lastSensorMs = 0;
uint32_t lastTxMs     = 0;
uint32_t txSequence   = 0;
uint16_t faultFlags   = 0;

float    usFilteredCm     = NAN;
float    distanceCm       = NAN;
float    waterStageCm     = NAN;
float    airTempC         = NAN;
float    pressureHpa      = NAN;
float    tiltDeg          = NAN;
float    motionMagnitudeG = NAN;
uint16_t batteryMv        = 0;

double   latitude      = 0.0;
double   longitude     = 0.0;
bool     gpsFix        = false;
uint32_t gpsSatellites = 0;

float    previousStageCm   = NAN;
uint32_t previousStageMs   = 0;
float    stageRateCmPerMin = NAN;

bool        hasPendingRelay = false;
SwarmPacket pendingRelayPkt{};
uint32_t    relayReleaseMs  = 0;

bool initUniversalMpu() {
    for (uint8_t addr : {0x68, 0x69}) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() != 0) continue;

        // Read WHO_AM_I (0x75)
        Wire.beginTransmission(addr);
        Wire.write(0x75);
        if (Wire.endTransmission(false) != 0) continue;
        if (Wire.requestFrom(addr, (uint8_t)1) != 1) continue;
        uint8_t id = Wire.read();

        // Wake device: PWR_MGMT_1 (0x6B) = 0x00
        Wire.beginTransmission(addr);
        Wire.write(0x6B);
        Wire.write(0x00);
        if (Wire.endTransmission() != 0) continue;
        delay(20);

        // Set Accel +-4G: ACCEL_CONFIG (0x1C) = 0x08 (8192 LSB/g)
        Wire.beginTransmission(addr);
        Wire.write(0x1C);
        Wire.write(0x08);
        Wire.endTransmission();

        mpuAddr   = addr;
        mpuWhoAmI = id;
        Serial.printf("{\"event\":\"imu_init\",\"addr\":\"0x%02X\",\"who_am_i\":\"0x%02X\"}\n", addr, id);
        return true;
    }
    return false;
}

bool readUniversalMpu(float &axG, float &ayG, float &azG) {
    Wire.beginTransmission(mpuAddr);
    Wire.write(0x3B); // ACCEL_XOUT_H
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(mpuAddr, (uint8_t)6) != 6) return false;

    int16_t rawX = (Wire.read() << 8) | Wire.read();
    int16_t rawY = (Wire.read() << 8) | Wire.read();
    int16_t rawZ = (Wire.read() << 8) | Wire.read();

    axG = rawX / 8192.0f;
    ayG = rawY / 8192.0f;
    azG = rawZ / 8192.0f;
    return true;
}

AlertLevel computeAlertLevel(float stage) {
    if (!isfinite(stage))            return ALERT_SENSOR_ERROR;
    if (stage >= CRITICAL_STAGE_CM)  return ALERT_CRITICAL;
    if (stage >= WARNING_STAGE_CM)   return ALERT_WARNING;
    return ALERT_NORMAL;
}

const char *alertLevelToStr(uint8_t lvl) {
    switch (lvl) {
        case ALERT_NORMAL:       return "NORMAL";
        case ALERT_WARNING:      return "WARNING";
        case ALERT_CRITICAL:     return "CRITICAL";
        default:                 return "SENSOR_ERROR";
    }
}

void updateGps() {
    while (GPSSerial.available()) {
        gps.encode(GPSSerial.read());
    }
    if (gps.location.isValid() && gps.location.age() < 5000) {
        latitude  = gps.location.lat();
        longitude = gps.location.lng();
        gpsFix    = true;
    } else {
        gpsFix = false;
    }
    gpsSatellites = gps.satellites.isValid() ? gps.satellites.value() : 0;
}

uint16_t readBatteryMv() {
    uint32_t rawMv = analogReadMilliVolts(PIN_VBAT_ADC);
    if (rawMv < 200) return 0;
    return static_cast<uint16_t>(rawMv * 2);
}

float readFilteredUltrasonicCm() {
    float valid[5];
    int n = 0;

    for (int i = 0; i < 5; i++) {
        digitalWrite(PIN_TRIG, LOW);
        delayMicroseconds(4);
        digitalWrite(PIN_TRIG, HIGH);
        delayMicroseconds(10);
        digitalWrite(PIN_TRIG, LOW);

        unsigned long uS = pulseIn(PIN_ECHO, HIGH, 30000UL);
        if (uS > 0) {
            float cm = (uS * 0.0343f) / 2.0f;
            if (cm >= 20.0f && cm <= 400.0f) {
                valid[n++] = cm;
            }
        }
        delay(35);
    }

    if (n == 0) return NAN;
    for (int i = 0; i < n - 1; i++) {
        for (int j = i + 1; j < n; j++) {
            if (valid[j] < valid[i]) { float t = valid[i]; valid[i] = valid[j]; valid[j] = t; }
        }
    }
    float rawCm = valid[n / 2];

    if (!isfinite(usFilteredCm)) {
        usFilteredCm = rawCm;
    } else if (fabsf(rawCm - usFilteredCm) > 60.0f) {
        usFilteredCm = (rawCm * 0.02f) + (usFilteredCm * 0.98f);
    } else {
        usFilteredCm = (rawCm * 0.40f) + (usFilteredCm * 0.60f);
    }
    return usFilteredCm;
}

void readSensors() {
    updateGps();
    faultFlags = 0;

    batteryMv  = readBatteryMv();
    distanceCm = readFilteredUltrasonicCm();

    if (isfinite(distanceCm)) {
        waterStageCm = max(0.0f, SENSOR_HEIGHT_CM - distanceCm);
    } else {
        waterStageCm = NAN;
        faultFlags |= FAULT_ULTRASONIC;
    }

    if (bmpReady) {
        airTempC    = bmp.readTemperature();
        pressureHpa = bmp.readPressure() / 100.0f;
        if (!isfinite(airTempC) || !isfinite(pressureHpa) ||
            pressureHpa < 300.0f || pressureHpa > 1200.0f) {
            airTempC = pressureHpa = NAN;
            faultFlags |= FAULT_BAROMETER;
        }
    } else {
        airTempC = pressureHpa = NAN;
        faultFlags |= FAULT_BAROMETER;
    }

    if (mpuReady) {
        float ax, ay, az;
        if (readUniversalMpu(ax, ay, az)) {
            float norm = sqrtf(ax * ax + ay * ay + az * az);
            if (norm > 0.05f) {
                float ratio = constrain(az / norm, -1.0f, 1.0f);
                tiltDeg          = acosf(ratio) * 180.0f / PI;
                motionMagnitudeG = fabsf(norm - 1.0f);
            } else {
                tiltDeg = motionMagnitudeG = NAN;
                faultFlags |= FAULT_IMU;
            }
        } else {
            tiltDeg = motionMagnitudeG = NAN;
            faultFlags |= FAULT_IMU;
        }
    } else {
        tiltDeg = motionMagnitudeG = NAN;
        faultFlags |= FAULT_IMU;
    }

    if (!gpsFix) faultFlags |= FAULT_GPS;

    uint32_t now = millis();
    if (isfinite(waterStageCm)) {
        if (isfinite(previousStageCm) && now > previousStageMs) {
            float minutes = (now - previousStageMs) / 60000.0f;
            if (minutes > 0.0f) {
                stageRateCmPerMin = (waterStageCm - previousStageCm) / minutes;
            }
        }
        previousStageCm = waterStageCm;
        previousStageMs = now;
    } else {
        stageRateCmPerMin = NAN;
    }
}

bool beginLoRa() {
    SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_NSS);
    LoRa.setPins(PIN_LORA_NSS, PIN_LORA_RST, PIN_LORA_DIO0);
    if (!LoRa.begin(LORA_FREQUENCY_HZ)) {
        Serial.println(F("{\"event\":\"error\",\"msg\":\"LoRa SX1278 init failed\"}"));
        return false;
    }
    LoRa.setSignalBandwidth(LORA_BANDWIDTH_HZ);
    LoRa.setSpreadingFactor(LORA_SPREADING_FACTOR);
    LoRa.setCodingRate4(LORA_CODING_RATE);
    LoRa.setSyncWord(LORA_SYNC_WORD);
    LoRa.setPreambleLength(8);
    LoRa.enableCrc();
    LoRa.setTxPower(LORA_TX_POWER_DBM, PA_OUTPUT_PA_BOOST_PIN);
    LoRa.receive();
    return true;
}

bool transmitPacket(const SwarmPacket &pkt) {
    if (!loraReady) return false;
    LoRa.beginPacket();
    LoRa.write(reinterpret_cast<const uint8_t *>(&pkt), sizeof(SwarmPacket));
    int ok = LoRa.endPacket();
    LoRa.receive();
    return ok == 1;
}

void buildAndSendOwnTelemetry() {
    SwarmPacket pkt{};
    pkt.magic       = SWARM_MAGIC;
    pkt.version     = SWARM_PROTO_VER;
    pkt.pkt_type    = PKT_TYPE_TELEMETRY;
    pkt.src_id      = LOCAL_NODE_ID;
    pkt.last_hop_id = LOCAL_NODE_ID;
    pkt.hop_count   = 0;
    pkt.ttl         = MESH_MAX_HOPS;
    pkt.alert_level = static_cast<uint8_t>(computeAlertLevel(waterStageCm));
    pkt.seq         = txSequence++;
    pkt.fault_mask  = faultFlags;
    pkt.vbat_mv     = batteryMv;
    pkt.dist_mm     = isfinite(distanceCm)   ? static_cast<int16_t>(lroundf(distanceCm * 10.0f))   : -1;
    pkt.stage_mm    = isfinite(waterStageCm) ? static_cast<int16_t>(lroundf(waterStageCm * 10.0f)) : -1;
    pkt.rate_mm_min = isfinite(stageRateCmPerMin)
                        ? static_cast<int16_t>(constrain(lroundf(stageRateCmPerMin * 10.0f), -32000L, 32000L))
                        : INT16_MIN;
    pkt.temp_c_x10     = isfinite(airTempC)    ? static_cast<int16_t>(lroundf(airTempC * 10.0f))     : INT16_MIN;
    pkt.press_pa_div10 = isfinite(pressureHpa) ? static_cast<uint16_t>(lroundf(pressureHpa * 10.0f)) : 0;
    pkt.tilt_deg_x10   = isfinite(tiltDeg)     ? static_cast<uint16_t>(lroundf(tiltDeg * 10.0f))     : UINT16_MAX;
    pkt.motion_mg      = isfinite(motionMagnitudeG)
                           ? static_cast<uint16_t>(min(65000L, lroundf(motionMagnitudeG * 1000.0f)))
                           : UINT16_MAX;
    pkt.lat_e7    = gpsFix ? static_cast<int32_t>(llround(latitude * 1e7))  : 0;
    pkt.lon_e7    = gpsFix ? static_cast<int32_t>(llround(longitude * 1e7)) : 0;
    pkt.sats      = static_cast<uint8_t>(min<uint32_t>(255, gpsSatellites));
    pkt.gps_valid = gpsFix ? 1 : 0;

    finalizePacket(pkt);
    seenCache.markSeen(pkt.src_id, pkt.seq);

    if (transmitPacket(pkt)) {
        if (txSequence % SEQ_SAVE_STRIDE == 0) prefs.putUInt("seq", txSequence);
        Serial.printf("[BUOY %u TX] seq=%lu temp=%.1fC press=%.1fhPa tilt=%.1fdeg stage=%.1fcm fault=0x%02X\n",
                      LOCAL_NODE_ID, static_cast<unsigned long>(pkt.seq),
                      airTempC, pressureHpa, tiltDeg, waterStageCm, pkt.fault_mask);
    }
}

void emitGatewayJson(const SwarmPacket &pkt, int rssi, float snr, bool isDuplicate) {
    JsonDocument doc;
    doc["event"]      = "rx_telemetry";
    doc["gateway_id"] = LOCAL_NODE_ID;
    doc["rx_ms"]      = millis();
    doc["dup"]        = isDuplicate;
    doc["src_id"]     = pkt.src_id;
    doc["last_hop"]   = pkt.last_hop_id;
    doc["hops"]       = pkt.hop_count;
    doc["ttl"]        = pkt.ttl;
    doc["seq"]        = pkt.seq;
    doc["rssi_dbm"]   = rssi;
    doc["snr_db"]     = serialized(String(snr, 1));
    doc["alert"]      = alertLevelToStr(pkt.alert_level);
    doc["fault"]      = pkt.fault_mask;
    doc["vbat_mv"]    = pkt.vbat_mv;
    if (pkt.dist_mm >= 0) doc["dist_cm"] = serialized(String(pkt.dist_mm / 10.0f, 1)); else doc["dist_cm"] = nullptr;
    if (pkt.stage_mm >= 0) doc["stage_cm"] = serialized(String(pkt.stage_mm / 10.0f, 1)); else doc["stage_cm"] = nullptr;
    if (pkt.rate_mm_min != INT16_MIN) doc["rate_cm_min"] = serialized(String(pkt.rate_mm_min / 10.0f, 2)); else doc["rate_cm_min"] = nullptr;
    if (pkt.temp_c_x10 != INT16_MIN) doc["temp_c"] = serialized(String(pkt.temp_c_x10 / 10.0f, 1)); else doc["temp_c"] = nullptr;
    if (pkt.press_pa_div10 > 0) doc["press_hpa"] = serialized(String(pkt.press_pa_div10 / 10.0f, 1)); else doc["press_hpa"] = nullptr;
    if (pkt.tilt_deg_x10 != UINT16_MAX) doc["tilt_deg"] = serialized(String(pkt.tilt_deg_x10 / 10.0f, 1)); else doc["tilt_deg"] = nullptr;
    if (pkt.motion_mg != UINT16_MAX) doc["motion_g"] = serialized(String(pkt.motion_mg / 1000.0f, 3)); else doc["motion_g"] = nullptr;
    doc["gps_ok"] = (pkt.gps_valid == 1);
    doc["sats"]   = pkt.sats;
    if (pkt.gps_valid == 1) {
        doc["lat"] = serialized(String(pkt.lat_e7 / 1e7, 7));
        doc["lon"] = serialized(String(pkt.lon_e7 / 1e7, 7));
    }
    serializeJson(doc, Serial);
    Serial.println();
}

void processIncomingRadio() {
    if (!loraReady) return;
    int packetSize = LoRa.parsePacket();
    if (!packetSize) return;
    int rssi = LoRa.packetRssi();
    float snr = LoRa.packetSnr();
    if (packetSize != static_cast<int>(sizeof(SwarmPacket))) {
        while (LoRa.available()) (void)LoRa.read();
        return;
    }
    SwarmPacket pkt{};
    LoRa.readBytes(reinterpret_cast<uint8_t *>(&pkt), sizeof(SwarmPacket));
    if (!validatePacket(pkt)) return;

    bool alreadySeen = seenCache.hasSeen(pkt.src_id, pkt.seq);
    if (!alreadySeen) seenCache.markSeen(pkt.src_id, pkt.seq);

    if (!IS_BUOY) {
        emitGatewayJson(pkt, rssi, snr, alreadySeen);
        digitalWrite(PIN_LED, !digitalRead(PIN_LED));
        return;
    }
    if (!alreadySeen && pkt.src_id != LOCAL_NODE_ID && pkt.ttl > 1) {
        SwarmPacket fwd = pkt;
        fwd.last_hop_id = LOCAL_NODE_ID;
        fwd.hop_count   = static_cast<uint8_t>(pkt.hop_count + 1);
        fwd.ttl         = static_cast<uint8_t>(pkt.ttl - 1);
        finalizePacket(fwd);
        pendingRelayPkt = fwd;
        hasPendingRelay = true;
        relayReleaseMs  = millis() + static_cast<uint32_t>(random(40, 220));
    }
}

void servicePendingRelay() {
    if (!IS_BUOY || !hasPendingRelay) return;
    if (static_cast<int32_t>(millis() - relayReleaseMs) >= 0) {
        hasPendingRelay = false;
        transmitPacket(pendingRelayPkt);
    }
}

void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(500);
    pinMode(PIN_LED, OUTPUT);
    digitalWrite(PIN_LED, LOW);
    randomSeed(static_cast<uint32_t>(ESP.getEfuseMac()));

    Serial.printf("{\"event\":\"boot\",\"label\":\"%s\",\"role\":%d,\"node_id\":%u,\"pkt_bytes\":%u}\n",
                  NODE_LABEL, NODE_ROLE, LOCAL_NODE_ID, static_cast<unsigned>(sizeof(SwarmPacket)));

    if (IS_BUOY) {
        Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
        Wire.setClock(100000);
        bmpReady = bmp.begin(0x76) || bmp.begin(0x77);
        if (bmpReady) {
            bmp.setSampling(Adafruit_BMP280::MODE_NORMAL, Adafruit_BMP280::SAMPLING_X2,
                            Adafruit_BMP280::SAMPLING_X16, Adafruit_BMP280::FILTER_X16,
                            Adafruit_BMP280::STANDBY_MS_500);
        }
        mpuReady = initUniversalMpu();

        pinMode(PIN_TRIG, OUTPUT);
        pinMode(PIN_ECHO, INPUT);
        digitalWrite(PIN_TRIG, LOW);

        GPSSerial.setRxBufferSize(512);
        GPSSerial.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
        analogReadResolution(12);
        prefs.begin("swarm", false);
        txSequence = prefs.getUInt("seq", 0) + SEQ_SAVE_STRIDE;
        prefs.putUInt("seq", txSequence);
    }

    loraReady = beginLoRa();
    if (!loraReady) faultFlags |= FAULT_LORA;
    lastSensorMs = millis() - SENSOR_INTERVAL_MS;
    lastTxMs     = millis() - TELEMETRY_INTERVAL_MS;
}

void loop() {
    processIncomingRadio();
    servicePendingRelay();
    if (!IS_BUOY) { delay(2); return; }

    updateGps();
    uint32_t now = millis();
    if (now - lastSensorMs >= SENSOR_INTERVAL_MS) {
        lastSensorMs = now;
        readSensors();
        digitalWrite(PIN_LED, !digitalRead(PIN_LED));
    }
    if (now - lastTxMs >= TELEMETRY_INTERVAL_MS) {
        lastTxMs = now;
        buildAndSendOwnTelemetry();
    }
    delay(2);
}