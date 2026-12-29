#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <LoRa.h>
#include <NewPing.h>
#include <TinyGPSPlus.h>
#include <ArduinoJson.h>
#include <Adafruit_BMP280.h>
#include <Preferences.h>
#include <esp_task_wdt.h>
#include <esp_idf_version.h>
#include <math.h>
#include "config.h"

// --------------------------- 42-BYTE BINARY PACKET --------------------------
static constexpr uint8_t SWARM_MAGIC        = 0xA5;
static constexpr uint8_t SWARM_PROTO_VER    = 0x01;
static constexpr uint8_t PKT_TYPE_TELEMETRY = 0x01;

enum AlertLevel : uint8_t {
    ALERT_NORMAL       = 0,
    ALERT_WARNING      = 1,
    ALERT_CRITICAL     = 2,
    ALERT_SENSOR_ERROR = 3
};

#pragma pack(push, 1)
struct SwarmPacket {
    uint8_t  magic;
    uint8_t  version;
    uint8_t  pkt_type;
    uint8_t  src_id;
    uint8_t  last_hop_id;
    uint8_t  hop_count;
    uint8_t  ttl;
    uint8_t  alert_level;
    uint32_t seq;
    uint16_t fault_mask;
    uint16_t vbat_mv;
    int16_t  dist_mm;
    int16_t  stage_mm;
    int16_t  rate_mm_min;
    int16_t  temp_c_x10;
    uint16_t press_pa_div10;
    uint16_t tilt_deg_x10;
    uint16_t motion_mg;
    int32_t  lat_e7;
    int32_t  lon_e7;
    uint8_t  sats;
    uint8_t  gps_valid;
    uint16_t crc16;
};
#pragma pack(pop)

static_assert(sizeof(SwarmPacket) == 42, "SwarmPacket must be 42 bytes");

uint16_t computeCrc16(const uint8_t *data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint16_t>(data[i]) << 8;
        for (uint8_t b = 0; b < 8; ++b) {
            crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) : (crc << 1);
        }
    }
    return crc;
}

void finalizePacket(SwarmPacket &pkt) {
    pkt.crc16 = computeCrc16(reinterpret_cast<const uint8_t *>(&pkt), sizeof(SwarmPacket) - sizeof(uint16_t));
}

bool validatePacket(const SwarmPacket &pkt) {
    if (pkt.magic != SWARM_MAGIC || pkt.version != SWARM_PROTO_VER) return false;
    return pkt.crc16 == computeCrc16(reinterpret_cast<const uint8_t *>(&pkt), sizeof(SwarmPacket) - sizeof(uint16_t));
}

class SeenCache {
public:
    bool hasSeen(uint8_t src, uint32_t seq) const {
        for (size_t i = 0; i < CAP; ++i) {
            if (used[i] && srcIds[i] == src && seqs[i] == seq) return true;
        }
        return false;
    }
    void markSeen(uint8_t src, uint32_t seq) {
        if (hasSeen(src, seq)) return;
        used[idx] = true;
        srcIds[idx] = src;
        seqs[idx] = seq;
        idx = (idx + 1) % CAP;
    }
private:
    static constexpr size_t CAP = 48;
    bool     used[CAP]{};
    uint8_t  srcIds[CAP]{};
    uint32_t seqs[CAP]{};
    size_t   idx = 0;
};

// --------------------------- HARDWARE STATE ---------------------------------
NewPing        *sonar    = nullptr;
TinyGPSPlus     gps;
HardwareSerial  GPSSerial(1);
Adafruit_BMP280 bmp;
Preferences     prefs;
SeenCache       seenCache;
bool            watchdogReady = false;
bool            prefsReady    = false;

bool    loraReady = false;
bool    bmpReady  = false;
bool    imuReady  = false;
uint8_t imuAddr   = 0x68;
int     usTrigPin = 32;
int     usEchoPin = 33;

uint32_t lastSensorMs = 0;
uint32_t lastTxMs     = 0;
uint32_t txSequence   = 0;
uint16_t faultFlags   = 0;

// Telemetry Variables
float    usFilteredCm      = NAN;
uint8_t  usMissStreak      = 0;
float    distanceCm        = NAN;
float    waterStageCm      = NAN;
float    previousStageCm   = NAN;
uint32_t previousStageMs   = 0;
float    stageRateCmPerMin = NAN;

float    airTempC          = NAN;
float    pressureHpa       = NAN;
float    tiltDeg           = NAN;
float    motionMagnitudeG  = NAN;
uint16_t batteryMv         = 0;

double   latitude          = 0.0;
double   longitude         = 0.0;
bool     gpsFix            = false;
uint32_t gpsSatellites     = 0;

// Multi-hop CSMA Relay Buffer
bool        hasPendingRelay = false;
SwarmPacket pendingRelayPkt{};
uint32_t    relayReleaseMs  = 0;

// --------------------------- DRIVER HELPERS ---------------------------------
uint8_t readSx1278Version(int nss) {
    pinMode(PIN_LORA_RST, OUTPUT);
    digitalWrite(PIN_LORA_RST, LOW);
    delay(10);
    digitalWrite(PIN_LORA_RST, HIGH);
    delay(15);

    pinMode(nss, OUTPUT);
    digitalWrite(nss, HIGH);
    SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, nss);
    SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(nss, LOW);
    SPI.transfer(0x42 & 0x7F);
    uint8_t ver = SPI.transfer(0x00);
    digitalWrite(nss, HIGH);
    SPI.endTransaction();
    return ver;
}

bool initLoRa() {
    const int candidates[2][2] = {
        {PIN_LORA_NSS_PRIMARY, PIN_LORA_DIO0},
        {PIN_LORA_NSS_FALLBACK, PIN_LORA_DIO0}
    };
    for (auto &c : candidates) {
        if (readSx1278Version(c[0]) == 0x12) {
            LoRa.setPins(c[0], PIN_LORA_RST, c[1]);
            if (LoRa.begin(LORA_FREQUENCY_HZ)) {
                LoRa.setSignalBandwidth(LORA_BANDWIDTH_HZ);
                LoRa.setSpreadingFactor(LORA_SPREADING_FACTOR);
                LoRa.setCodingRate4(LORA_CODING_RATE);
                LoRa.setSyncWord(LORA_SYNC_WORD);
                LoRa.setPreambleLength(8);
                LoRa.enableCrc();
                LoRa.setTxPower(LORA_TX_POWER_DBM, PA_OUTPUT_PA_BOOST_PIN);
                LoRa.receive();
                Serial.printf("[INIT] LoRa SX1278 active (NSS=%d, DIO0=%d, 433.92 MHz)\n", c[0], c[1]);
                return true;
            }
        }
    }
    return false;
}

bool initImu() {
    for (uint8_t addr : {0x68, 0x69}) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() != 0) continue;

        Wire.beginTransmission(addr);
        Wire.write(0x6B); // PWR_MGMT_1 -> Wake
        Wire.write(0x00);
        if (Wire.endTransmission() != 0) continue;
        delay(20);

        Wire.beginTransmission(addr);
        Wire.write(0x1C); // ACCEL_CONFIG -> +/-4g (8192 LSB/g)
        Wire.write(0x08);
        Wire.endTransmission();

        imuAddr = addr;
        return true;
    }
    return false;
}

bool readImuAccel(float &axG, float &ayG, float &azG) {
    if (!imuReady) return false;
    Wire.beginTransmission(imuAddr);
    Wire.write(0x3B);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(imuAddr, (uint8_t)6) != 6) return false;

    int16_t rx = (Wire.read() << 8) | Wire.read();
    int16_t ry = (Wire.read() << 8) | Wire.read();
    int16_t rz = (Wire.read() << 8) | Wire.read();
    axG = rx / 8192.0f;
    ayG = ry / 8192.0f;
    azG = rz / 8192.0f;
    return true;
}

void initUltrasonic() {
    const int pairs[2][2] = {
        {PIN_US_TRIG_PRIMARY, PIN_US_ECHO_PRIMARY},
        {PIN_US_TRIG_FALLBACK, PIN_US_ECHO_FALLBACK}
    };
    for (auto &p : pairs) {
        NewPing *probe = new NewPing(p[0], p[1], 400);
        delay(40);
        unsigned int uS = probe->ping_median(5);
        float cm = (uS / 2.0f) * 0.0343f;
        if (uS > 0 && cm >= 20.0f && cm <= 400.0f) {
            sonar = probe;
            usTrigPin = p[0];
            usEchoPin = p[1];
            Serial.printf("[INIT] JSN-SR04T active on TRIG=%d, ECHO=%d (%.1f cm)\n", usTrigPin, usEchoPin, cm);
            return;
        }
        delete probe;
    }
    // Default to standard project pins (32, 33)
    usTrigPin = PIN_US_TRIG_PRIMARY;
    usEchoPin = PIN_US_ECHO_PRIMARY;
    sonar = new NewPing(usTrigPin, usEchoPin, 400);
    Serial.printf("[INIT] JSN-SR04T armed on TRIG=%d, ECHO=%d\n", usTrigPin, usEchoPin);
}

float readFilteredUltrasonicCm() {
    if (!sonar) return NAN;
    unsigned int uS = sonar->ping_median(7);
    if (uS == 0) return NAN;

    float rawCm = (uS / 2.0f) * 0.0343f;
    if (rawCm < 20.0f || rawCm > 400.0f) return NAN;

    // Adaptive wave-outlier EMA filter
    if (!isfinite(usFilteredCm)) {
        usFilteredCm = rawCm;
    } else if (fabsf(rawCm - usFilteredCm) > 60.0f) {
        usFilteredCm = (rawCm * 0.02f) + (usFilteredCm * 0.98f);
    } else {
        usFilteredCm = (rawCm * 0.40f) + (usFilteredCm * 0.60f);
    }
    return usFilteredCm;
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
    return (rawMv < 200) ? 0 : static_cast<uint16_t>(rawMv * 2);
}

AlertLevel computeAlertLevel(float stage, uint16_t faults) {
    if (isfinite(stage)) {
        if (stage >= CRITICAL_STAGE_CM) return ALERT_CRITICAL;
        if (stage >= WARNING_STAGE_CM)  return ALERT_WARNING;
        return ALERT_NORMAL;
    }
    if ((faults & (FAULT_BAROMETER | FAULT_IMU)) == (FAULT_BAROMETER | FAULT_IMU)) {
        return ALERT_SENSOR_ERROR;
    }
    return ALERT_NORMAL; // Graceful degradation: keep reporting healthy barometer/IMU/GPS
}

const char *alertLevelToStr(uint8_t lvl) {
    switch (lvl) {
        case ALERT_NORMAL:   return "NORMAL";
        case ALERT_WARNING:  return "WARNING";
        case ALERT_CRITICAL: return "CRITICAL";
        default:             return "SENSOR_ERROR";
    }
}

void sampleSensors() {
    updateGps();
    faultFlags = 0;
    batteryMv  = readBatteryMv();

    // 1. Ultrasonic water stage (holds last valid reading across up to 3 transient wave scatter misses)
    float dCm = readFilteredUltrasonicCm();
    if (isfinite(dCm)) {
        usMissStreak = 0;
        distanceCm   = dCm;
        waterStageCm = max(0.0f, SENSOR_HEIGHT_CM - distanceCm);
    } else {
        usMissStreak++;
        if (usMissStreak > 3) {
            distanceCm   = NAN;
            waterStageCm = NAN;
            faultFlags  |= FAULT_ULTRASONIC;
        }
    }

    // 2. BMP280 Barometer
    if (bmpReady) {
        airTempC    = bmp.readTemperature();
        pressureHpa = bmp.readPressure() / 100.0f;
        if (!isfinite(airTempC) || !isfinite(pressureHpa) || pressureHpa < 300.0f || pressureHpa > 1200.0f) {
            airTempC = pressureHpa = NAN;
            faultFlags |= FAULT_BAROMETER;
        }
    } else {
        faultFlags |= FAULT_BAROMETER;
    }

    // 3. IMU Tilt & Wave Motion
    float ax, ay, az;
    if (readImuAccel(ax, ay, az)) {
        float norm = sqrtf(ax * ax + ay * ay + az * az);
        if (norm > 0.05f) {
            tiltDeg          = acosf(constrain(az / norm, -1.0f, 1.0f)) * 180.0f / PI;
            motionMagnitudeG = fabsf(norm - 1.0f);
        } else {
            tiltDeg = motionMagnitudeG = NAN;
            faultFlags |= FAULT_IMU;
        }
    } else {
        tiltDeg = motionMagnitudeG = NAN;
        faultFlags |= FAULT_IMU;
    }

    if (!gpsFix)    faultFlags |= FAULT_GPS;
    if (!loraReady) faultFlags |= FAULT_LORA;

    // 4. Rate of stage rise (cm/min)
    uint32_t now = millis();
    if (isfinite(waterStageCm)) {
        if (isfinite(previousStageCm) && now > previousStageMs) {
            float mins = (now - previousStageMs) / 60000.0f;
            if (mins > 0.0f) stageRateCmPerMin = (waterStageCm - previousStageCm) / mins;
        }
        previousStageCm = waterStageCm;
        previousStageMs = now;
    } else {
        stageRateCmPerMin = NAN;
    }
}

// --------------------------- MESH TX / RX / RELAY ---------------------------
bool transmitPacket(const SwarmPacket &pkt) {
    if (!loraReady) return false;
    LoRa.beginPacket();
    LoRa.write(reinterpret_cast<const uint8_t *>(&pkt), sizeof(SwarmPacket));
    int ok = LoRa.endPacket();
    LoRa.receive();
    return (ok == 1);
}

void buildAndSendTelemetry() {
    SwarmPacket pkt{};
    pkt.magic          = SWARM_MAGIC;
    pkt.version        = SWARM_PROTO_VER;
    pkt.pkt_type       = PKT_TYPE_TELEMETRY;
    pkt.src_id         = LOCAL_NODE_ID;
    pkt.last_hop_id    = LOCAL_NODE_ID;
    pkt.hop_count      = 0;
    pkt.ttl            = MESH_MAX_HOPS;
    pkt.alert_level    = static_cast<uint8_t>(computeAlertLevel(waterStageCm, faultFlags));
    pkt.seq            = txSequence++;
    pkt.fault_mask     = faultFlags;
    pkt.vbat_mv        = batteryMv;
    pkt.dist_mm        = isfinite(distanceCm)   ? static_cast<int16_t>(lroundf(distanceCm * 10.0f))   : -1;
    pkt.stage_mm       = isfinite(waterStageCm) ? static_cast<int16_t>(lroundf(waterStageCm * 10.0f)) : -1;
    pkt.rate_mm_min    = isfinite(stageRateCmPerMin)
                           ? static_cast<int16_t>(constrain(lroundf(stageRateCmPerMin * 10.0f), -32000L, 32000L))
                           : INT16_MIN;
    pkt.temp_c_x10     = isfinite(airTempC)    ? static_cast<int16_t>(lroundf(airTempC * 10.0f))     : INT16_MIN;
    pkt.press_pa_div10 = isfinite(pressureHpa) ? static_cast<uint16_t>(lroundf(pressureHpa * 10.0f)) : 0;
    pkt.tilt_deg_x10   = isfinite(tiltDeg)     ? static_cast<uint16_t>(lroundf(tiltDeg * 10.0f))     : UINT16_MAX;
    pkt.motion_mg      = isfinite(motionMagnitudeG)
                           ? static_cast<uint16_t>(min(65000L, lroundf(motionMagnitudeG * 1000.0f)))
                           : UINT16_MAX;
    pkt.lat_e7         = gpsFix ? static_cast<int32_t>(llround(latitude * 1e7))  : 0;
    pkt.lon_e7         = gpsFix ? static_cast<int32_t>(llround(longitude * 1e7)) : 0;
    pkt.sats           = static_cast<uint8_t>(min<uint32_t>(255, gpsSatellites));
    pkt.gps_valid      = gpsFix ? 1 : 0;

    finalizePacket(pkt);
    seenCache.markSeen(pkt.src_id, pkt.seq);

    if (transmitPacket(pkt)) {
        if (prefsReady && txSequence % SEQ_SAVE_STRIDE == 0 &&
            prefs.putUInt("seq", txSequence + SEQ_SAVE_STRIDE) != sizeof(uint32_t)) {
            Serial.println("{\"event\":\"error\",\"msg\":\"sequence reservation save failed\"}");
        }
        Serial.printf("[BUOY %u TX] seq=%lu | Stage=%.1fcm | T=%.1fC P=%.1fhPa | Tilt=%.1fdeg | Sats=%lu | Fault=0x%02X\n",
                      LOCAL_NODE_ID, static_cast<unsigned long>(pkt.seq),
                      waterStageCm, airTempC, pressureHpa, tiltDeg,
                      static_cast<unsigned long>(gpsSatellites), pkt.fault_mask);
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

    int rssi  = LoRa.packetRssi();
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
        digitalWrite(PIN_LED_SAFE, !digitalRead(PIN_LED_SAFE));
        return;
    }

    // Multi-hop CSMA relay for unseen peer packets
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

void initializeWatchdog() {
#if ESP_IDF_VERSION_MAJOR >= 5
    esp_task_wdt_config_t config{};
    config.timeout_ms = 15000;
    config.idle_core_mask = (1U << portNUM_PROCESSORS) - 1U;
    config.trigger_panic = true;
    esp_err_t initResult = esp_task_wdt_init(&config);
#else
    esp_err_t initResult = esp_task_wdt_init(15, true);
#endif
    if (initResult != ESP_OK && initResult != ESP_ERR_INVALID_STATE) {
        Serial.printf("[ERROR] Task watchdog init failed: %s\n", esp_err_to_name(initResult));
        return;
    }

    esp_err_t addResult = esp_task_wdt_add(NULL);
    if (addResult == ESP_OK) {
        watchdogReady = true;
    } else {
        Serial.printf("[ERROR] Task watchdog registration failed: %s\n", esp_err_to_name(addResult));
    }
}

// --------------------------- MAIN ENTRY POINTS ------------------------------
void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(500);
    initializeWatchdog();
    pinMode(PIN_LED_SAFE, OUTPUT);
    digitalWrite(PIN_LED_SAFE, LOW);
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
            Serial.println("[INIT] BMP280 active");
        }

        imuReady = initImu();
        if (imuReady) Serial.printf("[INIT] IMU active at 0x%02X\n", imuAddr);

        initUltrasonic();

        GPSSerial.setRxBufferSize(512);
        GPSSerial.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
        analogReadResolution(12);

        prefsReady = prefs.begin("swarm", false);
        if (prefsReady) {
            txSequence = prefs.getUInt("seq", 0);
            if (prefs.putUInt("seq", txSequence + SEQ_SAVE_STRIDE) != sizeof(uint32_t)) {
                Serial.println("{\"event\":\"error\",\"msg\":\"initial sequence reservation failed\"}");
            }
        } else {
            Serial.println("{\"event\":\"error\",\"msg\":\"sequence persistence unavailable\"}");
        }
    }

    loraReady = initLoRa();
    if (!loraReady) {
        faultFlags |= FAULT_LORA;
        Serial.println("{\"event\":\"error\",\"msg\":\"LoRa SX1278 init failed\"}");
    }

    lastSensorMs = millis() - SENSOR_INTERVAL_MS;
    lastTxMs     = millis() - TELEMETRY_INTERVAL_MS;
}

void loop() {
    if (watchdogReady) {
        esp_err_t resetResult = esp_task_wdt_reset();
        if (resetResult != ESP_OK) {
            Serial.printf("[ERROR] Task watchdog reset failed: %s\n", esp_err_to_name(resetResult));
            watchdogReady = false;
        }
    }
    processIncomingRadio();
    servicePendingRelay();

    if (!IS_BUOY) {
        delay(2);
        return;
    }

    updateGps();
    uint32_t now = millis();

    if (now - lastSensorMs >= SENSOR_INTERVAL_MS) {
        lastSensorMs = now;
        sampleSensors();
        digitalWrite(PIN_LED_SAFE, !digitalRead(PIN_LED_SAFE));
    }

    if (now - lastTxMs >= TELEMETRY_INTERVAL_MS) {
        lastTxMs = now;
        buildAndSendTelemetry();
    }

    delay(2);
}