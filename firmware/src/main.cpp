/*
 * ============================================================================
 *  OFF-GRID SWARM MESH (BUOY-BOTS) — SELF-HEALING MASTER FIRMWARE V2.0
 *  Layer 1: Multi-Strategy Hardware Auto-Discovery & Verification
 *  Layer 2: Software/Protocol Self-Audit, Fault Isolation & NVS Persistence
 *  Layer 3: Production Multi-Hop LoRa Telemetry (Buoy & Gateway Unified)
 * ============================================================================
 */

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <LoRa.h>
#include <NewPing.h>
#include <TinyGPSPlus.h>
#include <ArduinoJson.h>
#include <Adafruit_BMP280.h>
#include <Preferences.h>
#include <esp_system.h>
#include <math.h>

// --------------------------- BUILD CONFIGURATION ----------------------------
#ifndef NODE_ROLE
#define NODE_ROLE 1 // 1 = Buoy Node (Sensors + Mesh Relay), 0 = Gateway Bridge
#endif

#ifndef NODE_ID
#define NODE_ID 1
#endif

#ifndef NODE_LABEL
#define NODE_LABEL "BUOY_01"
#endif

#ifndef MESH_MAX_HOPS
#define MESH_MAX_HOPS 3
#endif

static constexpr bool IS_BUOY = (NODE_ROLE == 1);
static constexpr uint8_t LOCAL_NODE_ID = static_cast<uint8_t>(NODE_ID);

// --------------------------- RADIO & HYDROLOGY ------------------------------
static constexpr long LORA_FREQUENCY_HZ = 433920000L; // 433.92 MHz ISM
static constexpr int LORA_TX_POWER_DBM = 10;          // Reliable bench/field margin
static constexpr long LORA_BANDWIDTH_HZ = 125000L;
static constexpr int LORA_SPREADING_FACTOR = 9;
static constexpr int LORA_CODING_RATE = 5; // 4/5
static constexpr uint8_t LORA_SYNC_WORD = 0x34;

static constexpr float SENSOR_HEIGHT_CM = 100.0f; // Transducer height above datum
static constexpr float WARNING_STAGE_CM = 50.0f;
static constexpr float CRITICAL_STAGE_CM = 70.0f;

static constexpr uint32_t SENSOR_INTERVAL_MS = 2000;
static constexpr uint32_t TELEMETRY_INTERVAL_MS = 10000;
static constexpr uint32_t SERIAL_BAUD = 115200;
static constexpr uint32_t SEQ_SAVE_STRIDE = 32;

// Fixed Bus Pins
static constexpr int PIN_I2C_SDA = 21;
static constexpr int PIN_I2C_SCL = 22;
static constexpr int PIN_LORA_SCK = 18;
static constexpr int PIN_LORA_MISO = 19;
static constexpr int PIN_LORA_MOSI = 23;
static constexpr int PIN_LORA_RST = 14;
static constexpr int PIN_VBAT_ADC = 34;
static constexpr int PIN_LED_SAFE = 25; // Kept off GPIO 2 so Ultrasonic ECHO on GPIO 2 never conflicts

// Fault Bitmask (Matches Python Dashboard & Logger)
static constexpr uint16_t FAULT_ULTRASONIC = 0x0001;
static constexpr uint16_t FAULT_IMU = 0x0002;
static constexpr uint16_t FAULT_BAROMETER = 0x0004;
static constexpr uint16_t FAULT_GPS = 0x0008;
static constexpr uint16_t FAULT_LORA = 0x0010;

// --------------------------- 42-BYTE BINARY PACKET --------------------------
static constexpr uint8_t SWARM_MAGIC = 0xA5;
static constexpr uint8_t SWARM_PROTO_VER = 0x01;
static constexpr uint8_t PKT_TYPE_TELEMETRY = 0x01;

enum AlertLevel : uint8_t
{
    ALERT_NORMAL = 0,
    ALERT_WARNING = 1,
    ALERT_CRITICAL = 2,
    ALERT_SENSOR_ERROR = 3
};

#pragma pack(push, 1)
struct SwarmPacket
{
    uint8_t magic;
    uint8_t version;
    uint8_t pkt_type;
    uint8_t src_id;
    uint8_t last_hop_id;
    uint8_t hop_count;
    uint8_t ttl;
    uint8_t alert_level;
    uint32_t seq;
    uint16_t fault_mask;
    uint16_t vbat_mv;
    int16_t dist_mm;
    int16_t stage_mm;
    int16_t rate_mm_min;
    int16_t temp_c_x10;
    uint16_t press_pa_div10;
    uint16_t tilt_deg_x10;
    uint16_t motion_mg;
    int32_t lat_e7;
    int32_t lon_e7;
    uint8_t sats;
    uint8_t gps_valid;
    uint16_t crc16;
};
#pragma pack(pop)

static_assert(sizeof(SwarmPacket) == 42, "SwarmPacket must be exactly 42 bytes");

uint16_t computeCrc16(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; ++i)
    {
        crc ^= static_cast<uint16_t>(data[i]) << 8;
        for (uint8_t b = 0; b < 8; ++b)
        {
            crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) : (crc << 1);
        }
    }
    return crc;
}

void finalizePacket(SwarmPacket &pkt)
{
    pkt.crc16 = computeCrc16(reinterpret_cast<const uint8_t *>(&pkt), sizeof(SwarmPacket) - sizeof(uint16_t));
}

bool validatePacket(const SwarmPacket &pkt)
{
    if (pkt.magic != SWARM_MAGIC || pkt.version != SWARM_PROTO_VER)
        return false;
    uint16_t expected = computeCrc16(reinterpret_cast<const uint8_t *>(&pkt), sizeof(SwarmPacket) - sizeof(uint16_t));
    return pkt.crc16 == expected;
}

class SeenCache
{
public:
    bool hasSeen(uint8_t src, uint32_t seq) const
    {
        for (size_t i = 0; i < CAP; ++i)
        {
            if (used[i] && srcIds[i] == src && seqs[i] == seq)
                return true;
        }
        return false;
    }
    void markSeen(uint8_t src, uint32_t seq)
    {
        if (hasSeen(src, seq))
            return;
        used[idx] = true;
        srcIds[idx] = src;
        seqs[idx] = seq;
        idx = (idx + 1) % CAP;
    }

private:
    static constexpr size_t CAP = 32;
    bool used[CAP]{};
    uint8_t srcIds[CAP]{};
    uint32_t seqs[CAP]{};
    size_t idx = 0;
};

// --------------------------- DISCOVERED HARDWARE PROFILE --------------------
enum UltrasonicDriverMode : uint8_t
{
    US_MODE_NONE = 0,
    US_MODE_NEWPING = 1,     // User's verified NewPing library mode
    US_MODE_DIRECT_ECHO = 2, // Edge-timed micros() fallback
    US_MODE_UART_9600 = 3    // SR04M-2 R19 bridged serial mode
};

struct HardwareProfile
{
    // LoRa
    bool loraOk = false;
    int loraNss = -1;
    int loraDio0 = -1;
    // I2C
    uint32_t i2cClock = 100000;
    bool bmpOk = false;
    uint8_t bmpAddr = 0;
    bool imuOk = false;
    uint8_t imuAddr = 0;
    uint8_t imuWhoAmI = 0;
    // Ultrasonic
    UltrasonicDriverMode usMode = US_MODE_NONE;
    int usTrig = -1;
    int usEcho = -1;
    // GPS
    bool gpsUartOk = false;
    int gpsRx = 16;
    int gpsTx = 17;
    uint32_t gpsBaud = 9600;
    // Software/NVS
    bool nvsOk = false;
};

HardwareProfile hw;
NewPing *sonarPtr = nullptr;
TinyGPSPlus gps;
HardwareSerial GPSSerial(1);
HardwareSerial USSerial(2);
Adafruit_BMP280 bmp;
Preferences prefs;
SeenCache seenCache;

// --------------------------- TELEMETRY STATE --------------------------------
uint32_t lastSensorMs = 0;
uint32_t lastTxMs = 0;
uint32_t txSequence = 0;
uint16_t faultFlags = 0;

// Ultrasonic Adaptive EMA Filter State (From User's Verified Code + Boot Lock)
float usTempVal2 = 0.0f;
bool usFilterLocked = false;
uint8_t usMissStreak = 0;
float distanceCm = NAN;
float waterStageCm = NAN;
float previousStageCm = NAN;
uint32_t previousStageMs = 0;
float stageRateCmPerMin = NAN;

// Environmental & Motion State
float airTempC = NAN;
float pressureHpa = NAN;
float tiltDeg = NAN;
float motionMagnitudeG = NAN;
uint16_t batteryMv = 0;

// GPS State
double latitude = 0.0;
double longitude = 0.0;
bool gpsFix = false;
uint32_t gpsSatellites = 0;
uint32_t gpsRxBytesTotal = 0;
uint32_t gpsNmeaSentences = 0;
bool streamRawGps = false;

// Mesh Relay Queue
bool hasPendingRelay = false;
SwarmPacket pendingRelayPkt{};
uint32_t relayReleaseMs = 0;

// ============================================================================
//  LAYER 1: HARDWARE AUTO-DISCOVERY & MULTI-METHOD VERIFICATION
// ============================================================================

uint8_t probeSx1278RegVersion(int nss, int rst)
{
    pinMode(rst, OUTPUT);
    digitalWrite(rst, LOW);
    delay(10);
    digitalWrite(rst, HIGH);
    delay(15);

    pinMode(nss, OUTPUT);
    digitalWrite(nss, HIGH);
    SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, nss);
    SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(nss, LOW);
    SPI.transfer(0x42 & 0x7F); // RegVersion
    uint8_t ver = SPI.transfer(0x00);
    digitalWrite(nss, HIGH);
    SPI.endTransaction();
    return ver;
}

bool discoverAndInitLoRa()
{
    Serial.println("\n[L1-1/4] Probing RA-02 LoRa (SX1278) across candidate SPI pins...");
    const int candidates[3][2] = {
        {27, 26}, // Project Buoy pinout
        {5, 26},  // Standard VSPI CS=5, DIO0=26
        {5, 2}    // Legacy VSPI CS=5, DIO0=2
    };

    for (auto &cand : candidates)
    {
        int nss = cand[0];
        int dio0 = cand[1];
        uint8_t ver = probeSx1278RegVersion(nss, PIN_LORA_RST);
        if (ver == 0x12)
        {
            LoRa.setPins(nss, PIN_LORA_RST, dio0);
            if (LoRa.begin(LORA_FREQUENCY_HZ))
            {
                LoRa.setSignalBandwidth(LORA_BANDWIDTH_HZ);
                LoRa.setSpreadingFactor(LORA_SPREADING_FACTOR);
                LoRa.setCodingRate4(LORA_CODING_RATE);
                LoRa.setSyncWord(LORA_SYNC_WORD);
                LoRa.setPreambleLength(8);
                LoRa.enableCrc();
                LoRa.setTxPower(LORA_TX_POWER_DBM, PA_OUTPUT_PA_BOOST_PIN);
                LoRa.receive();

                hw.loraOk = true;
                hw.loraNss = nss;
                hw.loraDio0 = dio0;
                Serial.printf("  [PASS] SX1278 locked on NSS=%d, DIO0=%d @ 433.92 MHz (RegVer=0x12)\n", nss, dio0);
                return true;
            }
        }
    }
    hw.loraOk = false;
    Serial.println("  [FAIL] SX1278 not found on NSS=27 or NSS=5. Check 3.3V, GND, SCK=18, MISO=19, MOSI=23, RST=14.");
    return false;
}

bool initUniversalImuAt(uint8_t addr)
{
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() != 0)
        return false;

    Wire.beginTransmission(addr);
    Wire.write(0x75); // WHO_AM_I
    if (Wire.endTransmission(false) != 0)
        return false;
    if (Wire.requestFrom(addr, (uint8_t)1) != 1)
        return false;
    uint8_t id = Wire.read();

    // Wake device: PWR_MGMT_1 (0x6B) = 0x00
    Wire.beginTransmission(addr);
    Wire.write(0x6B);
    Wire.write(0x00);
    if (Wire.endTransmission() != 0)
        return false;
    delay(20);

    // Configure Accelerometer +-4G (8192 LSB/g): ACCEL_CONFIG (0x1C) = 0x08
    Wire.beginTransmission(addr);
    Wire.write(0x1C);
    Wire.write(0x08);
    Wire.endTransmission();

    hw.imuOk = true;
    hw.imuAddr = addr;
    hw.imuWhoAmI = id;
    return true;
}

void discoverAndInitI2C()
{
    Serial.println("\n[L1-2/4] Scanning I2C Bus (SDA=21, SCL=22) for BMP280 & IMU...");
    hw.bmpOk = false;
    hw.imuOk = false;

    // Strategy A: 100 kHz standard mode; Strategy B: 50 kHz fallback for long breadboard wires
    for (uint32_t clk : {100000UL, 50000UL})
    {
        Wire.end();
        delay(10);
        Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
        Wire.setClock(clk);

        int foundCount = 0;
        for (uint8_t addr = 1; addr < 127; addr++)
        {
            Wire.beginTransmission(addr);
            if (Wire.endTransmission() == 0)
            {
                foundCount++;
                Serial.printf("  [I2C @ %lukHz] Device ACK at 0x%02X\n", clk / 1000UL, addr);
            }
        }
        if (foundCount > 0)
        {
            hw.i2cClock = clk;
            break;
        }
    }

    for (uint8_t addr : {0x76, 0x77})
    {
        if (bmp.begin(addr))
        {
            bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,
                            Adafruit_BMP280::SAMPLING_X2,
                            Adafruit_BMP280::SAMPLING_X16,
                            Adafruit_BMP280::FILTER_X16,
                            Adafruit_BMP280::STANDBY_MS_500);
            hw.bmpOk = true;
            hw.bmpAddr = addr;
            Serial.printf("  [PASS] BMP280 initialized at 0x%02X (T=%.1fC, P=%.1fhPa)\n",
                          addr, bmp.readTemperature(), bmp.readPressure() / 100.0f);
            break;
        }
    }
    if (!hw.bmpOk)
    {
        Serial.println("  [WARN] BMP280 not detected at 0x76/0x77.");
    }

    for (uint8_t addr : {0x68, 0x69})
    {
        if (initUniversalImuAt(addr))
        {
            Serial.printf("  [PASS] IMU initialized at 0x%02X (WHO_AM_I=0x%02X)\n", addr, hw.imuWhoAmI);
            break;
        }
    }
    if (!hw.imuOk)
    {
        Serial.println("  [WARN] IMU not detected at 0x68/0x69.");
    }
}

float directEdgePingCm(int trig, int echo)
{
    pinMode(trig, OUTPUT);
    pinMode(echo, INPUT);
    digitalWrite(trig, LOW);
    delayMicroseconds(4);
    digitalWrite(trig, HIGH);
    delayMicroseconds(10);
    digitalWrite(trig, LOW);

    // Wait for rising edge (max 5 ms)
    uint32_t tWait = micros();
    while (digitalRead(echo) == LOW)
    {
        if (micros() - tWait > 5000UL)
            return -1.0f;
    }
    uint32_t tStart = micros();
    while (digitalRead(echo) == HIGH)
    {
        if (micros() - tStart > 28000UL)
            return -1.0f;
    }
    uint32_t dur = micros() - tStart;
    float cm = (dur * 0.0343f) / 2.0f;
    return (cm >= 18.0f && cm <= 400.0f) ? cm : -1.0f;
}

float probeUartUltrasonicCm(int rxPin, int txPin)
{
    USSerial.end();
    USSerial.begin(9600, SERIAL_8N1, rxPin, txPin);
    uint32_t t0 = millis();
    uint8_t buf[4];
    int idx = 0;
    while (millis() - t0 < 250)
    {
        while (USSerial.available())
        {
            uint8_t b = USSerial.read();
            if (idx == 0 && b != 0xFF)
                continue;
            buf[idx++] = b;
            if (idx == 4)
            {
                uint8_t sum = (buf[0] + buf[1] + buf[2]) & 0xFF;
                if (sum == buf[3])
                {
                    uint16_t mm = (static_cast<uint16_t>(buf[1]) << 8) | buf[2];
                    float cm = mm / 10.0f;
                    if (cm >= 18.0f && cm <= 450.0f)
                        return cm;
                }
                idx = 0;
            }
        }
    }
    return -1.0f;
}

void discoverAndInitUltrasonic()
{
    Serial.println("\n[L1-3/4] Probing JSN-SR04T / SR04M-2 Ultrasonic across pins & driver modes...");
    if (sonarPtr != nullptr)
    {
        delete sonarPtr;
        sonarPtr = nullptr;
    }
    hw.usMode = US_MODE_NONE;

    const int pinPairs[2][2] = {
        {4, 2},  // User's verified working pins from standalone test
        {32, 33} // Project config.h pins
    };

    // Method 1: User's verified NewPing library mode
    for (auto &pair : pinPairs)
    {
        int trig = pair[0], echo = pair[1];
        NewPing *candidate = new NewPing(trig, echo, 400);
        delay(40);
        unsigned int uS = candidate->ping_median(5);
        float cm = (uS / 2.0f) * 0.0343f;
        if (uS > 0 && cm >= 18.0f && cm <= 400.0f)
        {
            sonarPtr = candidate;
            hw.usMode = US_MODE_NEWPING;
            hw.usTrig = trig;
            hw.usEcho = echo;
            Serial.printf("  [PASS] NewPing locked on TRIG=%d, ECHO=%d (Initial=%.1f cm)\n", trig, echo, cm);
            return;
        }
        delete candidate;
        delay(50);
    }

    // Method 2: Direct edge-timed micros() capture fallback
    for (auto &pair : pinPairs)
    {
        int trig = pair[0], echo = pair[1];
        for (int attempt = 0; attempt < 3; attempt++)
        {
            float cm = directEdgePingCm(trig, echo);
            if (cm > 0)
            {
                hw.usMode = US_MODE_DIRECT_ECHO;
                hw.usTrig = trig;
                hw.usEcho = echo;
                Serial.printf("  [PASS] Direct-Echo locked on TRIG=%d, ECHO=%d (Initial=%.1f cm)\n", trig, echo, cm);
                return;
            }
            delay(40);
        }
    }

    // Method 3: 9600-baud UART serial mode (if R19 is bridged on SR04M-2)
    for (auto &pair : pinPairs)
    {
        float cm = probeUartUltrasonicCm(pair[1], pair[0]);
        if (cm > 0)
        {
            hw.usMode = US_MODE_UART_9600;
            hw.usTrig = pair[0];
            hw.usEcho = pair[1];
            Serial.printf("  [PASS] Serial-UART Ultrasonic locked on RX=%d, TX=%d (Initial=%.1f cm)\n", pair[1], pair[0], cm);
            return;
        }
    }

    // Default to user's verified (4, 2) with NewPing so hot-plugging recovers automatically
    hw.usMode = US_MODE_NEWPING;
    hw.usTrig = 4;
    hw.usEcho = 2;
    sonarPtr = new NewPing(4, 2, 400);
    Serial.println("  [WARN] No echo during boot probe. Armed auto-recovery on TRIG=4, ECHO=2 (check 5V VIN & target >25cm).");
}

bool testGpsPort(int rxPin, int txPin, uint32_t baud)
{
    GPSSerial.end();
    GPSSerial.setRxBufferSize(512);
    GPSSerial.begin(baud, SERIAL_8N1, rxPin, txPin);

    uint32_t t0 = millis();
    int validAscii = 0;
    bool sawNmeaHeader = false;
    while (millis() - t0 < 1400)
    {
        while (GPSSerial.available())
        {
            char c = static_cast<char>(GPSSerial.read());
            gpsRxBytesTotal++;
            if (c == '$')
                sawNmeaHeader = true;
            if ((c >= 32 && c <= 126) || c == '\r' || c == '\n')
                validAscii++;
            if (gps.encode(c))
                gpsNmeaSentences++;
        }
    }
    return (sawNmeaHeader && validAscii >= 8);
}

void discoverAndInitGps()
{
    Serial.println("\n[L1-4/4] Probing u-blox NEO-6M GPS across pin pairs & baud rates...");
    const int pairs[2][2] = {{16, 17}, {17, 16}};
    const uint32_t bauds[2] = {9600, 38400};

    for (auto &pair : pairs)
    {
        for (uint32_t b : bauds)
        {
            if (testGpsPort(pair[0], pair[1], b))
            {
                hw.gpsUartOk = true;
                hw.gpsRx = pair[0];
                hw.gpsTx = pair[1];
                hw.gpsBaud = b;
                Serial.printf("  [PASS] NEO-6M NMEA stream locked on ESP32 RX=%d, TX=%d @ %lu baud!\n",
                              hw.gpsRx, hw.gpsTx, static_cast<unsigned long>(hw.gpsBaud));
                return;
            }
        }
    }

    // Keep standard RX=16, TX=17 @ 9600 active in case module finishes cold-booting later
    GPSSerial.end();
    GPSSerial.setRxBufferSize(512);
    GPSSerial.begin(9600, SERIAL_8N1, 16, 17);
    hw.gpsUartOk = false;
    hw.gpsRx = 16;
    hw.gpsTx = 17;
    hw.gpsBaud = 9600;
    Serial.println("  [WARN] Zero NMEA bytes on (16,17) or (17,16). Check NEO-6M VCC/GND & GPS_TX -> GPIO16.");
}

// ============================================================================
//  LAYER 2: SOFTWARE & PROTOCOL LAYER INSPECTION & AUTO-REPAIR
// ============================================================================

const char *resetReasonStr(esp_reset_reason_t r)
{
    switch (r)
    {
    case ESP_RST_POWERON:
        return "POWERON_CLEAN";
    case ESP_RST_SW:
        return "SOFTWARE_RESET";
    case ESP_RST_PANIC:
        return "EXCEPTION_PANIC";
    case ESP_RST_INT_WDT:
        return "INTERRUPT_WDT";
    case ESP_RST_TASK_WDT:
        return "TASK_WDT";
    case ESP_RST_BROWNOUT:
        return "BROWNOUT_VOLTAGE_DROP";
    default:
        return "OTHER";
    }
}

void runSoftwareLayerAudit()
{
    Serial.println("\n[L2] Running Software & Protocol Layer Audit...");
    esp_reset_reason_t rr = esp_reset_reason();
    Serial.printf("  -> Reset Reason : %s\n", resetReasonStr(rr));
    if (rr == ESP_RST_BROWNOUT)
    {
        Serial.println("  [ALERT] Brownout detected! Add 100uF capacitor across 3.3V/GND or check USB cable.");
    }

    hw.nvsOk = prefs.begin("swarm_v2", false);
    if (hw.nvsOk)
    {
        uint32_t bootCount = prefs.getUInt("boots", 0) + 1;
        prefs.putUInt("boots", bootCount);
        txSequence = prefs.getUInt("seq", 0) + SEQ_SAVE_STRIDE;
        prefs.putUInt("seq", txSequence);

        // Persist discovered hardware configuration
        prefs.putInt("us_trig", hw.usTrig);
        prefs.putInt("us_echo", hw.usEcho);
        prefs.putInt("lora_nss", hw.loraNss);
        prefs.putInt("gps_rx", hw.gpsRx);
        prefs.putULong("gps_baud", hw.gpsBaud);
        Serial.printf("  -> NVS Flash    : OK (boot #%lu, next seq=%lu)\n",
                      static_cast<unsigned long>(bootCount), static_cast<unsigned long>(txSequence));
    }
    else
    {
        Serial.println("  [WARN] NVS mount failed; running with RAM sequence counter.");
    }

    Serial.printf("  -> Free Heap    : %lu bytes | Packet Wire Size: %u bytes (CRC16=ON)\n",
                  static_cast<unsigned long>(ESP.getFreeHeap()),
                  static_cast<unsigned>(sizeof(SwarmPacket)));
}

// ============================================================================
//  SENSOR ACQUISITION (WITH USER'S EXACT ADAPTIVE EMA FILTER)
// ============================================================================

float readFilteredUltrasonicCm()
{
    float rawCm = NAN;

    if (hw.usMode == US_MODE_NEWPING && sonarPtr != nullptr)
    {
        // User's verified 10-ping median filter from standalone sketch
        unsigned int uS = sonarPtr->ping_median(10);
        if (uS > 0)
        {
            float d = (uS / 2.0f) * 0.0343f;
            if (d >= 18.0f && d <= 400.0f)
                rawCm = d;
        }
        // Self-healing fallback: if (4,2) misses, transparently probe (32,33) once
        if (!isfinite(rawCm))
        {
            int altTrig = (hw.usTrig == 4) ? 32 : 4;
            int altEcho = (hw.usEcho == 2) ? 33 : 2;
            float altD = directEdgePingCm(altTrig, altEcho);
            if (altD > 0)
            {
                delete sonarPtr;
                hw.usTrig = altTrig;
                hw.usEcho = altEcho;
                sonarPtr = new NewPing(hw.usTrig, hw.usEcho, 400);
                rawCm = altD;
                Serial.printf("[AUTO-HEAL] Ultrasonic switched to active pins TRIG=%d, ECHO=%d\n",
                              hw.usTrig, hw.usEcho);
            }
        }
    }
    else if (hw.usMode == US_MODE_DIRECT_ECHO)
    {
        float samples[5];
        int n = 0;
        for (int i = 0; i < 5; i++)
        {
            float d = directEdgePingCm(hw.usTrig, hw.usEcho);
            if (d > 0)
                samples[n++] = d;
            delay(30);
        }
        if (n > 0)
        {
            for (int i = 0; i < n - 1; i++)
                for (int j = i + 1; j < n; j++)
                    if (samples[j] < samples[i])
                    {
                        float t = samples[i];
                        samples[i] = samples[j];
                        samples[j] = t;
                    }
            rawCm = samples[n / 2];
        }
    }
    else if (hw.usMode == US_MODE_UART_9600)
    {
        float d = probeUartUltrasonicCm(hw.usEcho, hw.usTrig);
        if (d > 0)
            rawCm = d;
    }

    if (!isfinite(rawCm))
        return NAN;

    // User's exact adaptive outlier-rejection EMA filter + instant boot lock
    if (!usFilterLocked)
    {
        usTempVal2 = rawCm;
        usFilterLocked = true;
    }
    else if ((rawCm - usTempVal2 > 60.0f) || (rawCm - usTempVal2 < -60.0f))
    {
        usTempVal2 = (rawCm * 0.02f) + (usTempVal2 * 0.98f);
    }
    else
    {
        usTempVal2 = (rawCm * 0.40f) + (usTempVal2 * 0.60f);
    }
    return usTempVal2;
}

bool readUniversalImu(float &axG, float &ayG, float &azG)
{
    if (!hw.imuOk)
        return false;
    Wire.beginTransmission(hw.imuAddr);
    Wire.write(0x3B);
    if (Wire.endTransmission(false) != 0)
        return false;
    if (Wire.requestFrom(hw.imuAddr, (uint8_t)6) != 6)
        return false;

    int16_t rx = (Wire.read() << 8) | Wire.read();
    int16_t ry = (Wire.read() << 8) | Wire.read();
    int16_t rz = (Wire.read() << 8) | Wire.read();
    axG = rx / 8192.0f;
    ayG = ry / 8192.0f;
    azG = rz / 8192.0f;
    return true;
}

void pollGpsNonBlocking()
{
    while (GPSSerial.available())
    {
        char c = static_cast<char>(GPSSerial.read());
        gpsRxBytesTotal++;
        if (!hw.gpsUartOk && c == '$')
        {
            hw.gpsUartOk = true;
            Serial.println("[AUTO-HEAL] NEO-6M NMEA stream came online!");
        }
        if (streamRawGps)
            Serial.write(c);
        if (gps.encode(c))
            gpsNmeaSentences++;
    }

    if (gps.location.isValid() && gps.location.age() < 5000)
    {
        latitude = gps.location.lat();
        longitude = gps.location.lng();
        gpsFix = true;
    }
    else
    {
        gpsFix = false;
    }
    gpsSatellites = gps.satellites.isValid() ? gps.satellites.value() : 0;
}

uint16_t readBatteryMv()
{
    uint32_t rawMv = analogReadMilliVolts(PIN_VBAT_ADC);
    if (rawMv < 200)
        return 0;
    return static_cast<uint16_t>(rawMv * 2);
}

AlertLevel computeAlertLevel(float stage, uint16_t faults)
{
    if (isfinite(stage))
    {
        if (stage >= CRITICAL_STAGE_CM)
            return ALERT_CRITICAL;
        if (stage >= WARNING_STAGE_CM)
            return ALERT_WARNING;
        return ALERT_NORMAL;
    }
    // Only report SENSOR_ERROR if all environmental/motion sensors are down too
    if ((faults & (FAULT_BAROMETER | FAULT_IMU)) == (FAULT_BAROMETER | FAULT_IMU))
    {
        return ALERT_SENSOR_ERROR;
    }
    return ALERT_NORMAL;
}

const char *alertLevelToStr(uint8_t lvl)
{
    switch (lvl)
    {
    case ALERT_NORMAL:
        return "NORMAL";
    case ALERT_WARNING:
        return "WARNING";
    case ALERT_CRITICAL:
        return "CRITICAL";
    default:
        return "SENSOR_ERROR";
    }
}

void sampleAllSensors()
{
    pollGpsNonBlocking();
    faultFlags = 0;
    batteryMv = readBatteryMv();

    // 1. Ultrasonic with 3-cycle transient dropout hold
    float dCm = readFilteredUltrasonicCm();
    if (isfinite(dCm))
    {
        usMissStreak = 0;
        distanceCm = dCm;
        waterStageCm = max(0.0f, SENSOR_HEIGHT_CM - distanceCm);
    }
    else
    {
        usMissStreak++;
        if (usMissStreak > 3)
        {
            distanceCm = NAN;
            waterStageCm = NAN;
            faultFlags |= FAULT_ULTRASONIC;
        }
    }

    // 2. BMP280 Barometer
    if (hw.bmpOk)
    {
        airTempC = bmp.readTemperature();
        pressureHpa = bmp.readPressure() / 100.0f;
        if (!isfinite(airTempC) || !isfinite(pressureHpa) ||
            pressureHpa < 300.0f || pressureHpa > 1200.0f)
        {
            airTempC = pressureHpa = NAN;
            faultFlags |= FAULT_BAROMETER;
        }
    }
    else
    {
        airTempC = pressureHpa = NAN;
        faultFlags |= FAULT_BAROMETER;
    }

    // 3. IMU Tilt & Wave Motion
    float ax, ay, az;
    if (readUniversalImu(ax, ay, az))
    {
        float norm = sqrtf(ax * ax + ay * ay + az * az);
        if (norm > 0.05f)
        {
            tiltDeg = acosf(constrain(az / norm, -1.0f, 1.0f)) * 180.0f / PI;
            motionMagnitudeG = fabsf(norm - 1.0f);
        }
        else
        {
            tiltDeg = motionMagnitudeG = NAN;
            faultFlags |= FAULT_IMU;
        }
    }
    else
    {
        tiltDeg = motionMagnitudeG = NAN;
        faultFlags |= FAULT_IMU;
    }

    // 4. GPS Fix Flag
    if (!gpsFix)
        faultFlags |= FAULT_GPS;
    if (!hw.loraOk)
        faultFlags |= FAULT_LORA;

    // 5. Stage Rate of Change (cm/min)
    uint32_t now = millis();
    if (isfinite(waterStageCm))
    {
        if (isfinite(previousStageCm) && now > previousStageMs)
        {
            float mins = (now - previousStageMs) / 60000.0f;
            if (mins > 0.0f)
                stageRateCmPerMin = (waterStageCm - previousStageCm) / mins;
        }
        previousStageCm = waterStageCm;
        previousStageMs = now;
    }
    else
    {
        stageRateCmPerMin = NAN;
    }
}

// ============================================================================
//  LAYER 3: LORA MESH TRANSMISSION, RELAYING & GATEWAY JSON BRIDGE
// ============================================================================

bool transmitPacket(const SwarmPacket &pkt)
{
    if (!hw.loraOk)
        return false;
    LoRa.beginPacket();
    LoRa.write(reinterpret_cast<const uint8_t *>(&pkt), sizeof(SwarmPacket));
    int ok = LoRa.endPacket();
    LoRa.receive();
    return (ok == 1);
}

void buildAndSendOwnTelemetry()
{
    SwarmPacket pkt{};
    pkt.magic = SWARM_MAGIC;
    pkt.version = SWARM_PROTO_VER;
    pkt.pkt_type = PKT_TYPE_TELEMETRY;
    pkt.src_id = LOCAL_NODE_ID;
    pkt.last_hop_id = LOCAL_NODE_ID;
    pkt.hop_count = 0;
    pkt.ttl = MESH_MAX_HOPS;
    pkt.alert_level = static_cast<uint8_t>(computeAlertLevel(waterStageCm, faultFlags));
    pkt.seq = txSequence++;
    pkt.fault_mask = faultFlags;
    pkt.vbat_mv = batteryMv;
    pkt.dist_mm = isfinite(distanceCm) ? static_cast<int16_t>(lroundf(distanceCm * 10.0f)) : -1;
    pkt.stage_mm = isfinite(waterStageCm) ? static_cast<int16_t>(lroundf(waterStageCm * 10.0f)) : -1;
    pkt.rate_mm_min = isfinite(stageRateCmPerMin)
                          ? static_cast<int16_t>(constrain(lroundf(stageRateCmPerMin * 10.0f), -32000L, 32000L))
                          : INT16_MIN;
    pkt.temp_c_x10 = isfinite(airTempC) ? static_cast<int16_t>(lroundf(airTempC * 10.0f)) : INT16_MIN;
    pkt.press_pa_div10 = isfinite(pressureHpa) ? static_cast<uint16_t>(lroundf(pressureHpa * 10.0f)) : 0;
    pkt.tilt_deg_x10 = isfinite(tiltDeg) ? static_cast<uint16_t>(lroundf(tiltDeg * 10.0f)) : UINT16_MAX;
    pkt.motion_mg = isfinite(motionMagnitudeG)
                        ? static_cast<uint16_t>(min(65000L, lroundf(motionMagnitudeG * 1000.0f)))
                        : UINT16_MAX;
    pkt.lat_e7 = gpsFix ? static_cast<int32_t>(llround(latitude * 1e7)) : 0;
    pkt.lon_e7 = gpsFix ? static_cast<int32_t>(llround(longitude * 1e7)) : 0;
    pkt.sats = static_cast<uint8_t>(min<uint32_t>(255, gpsSatellites));
    pkt.gps_valid = gpsFix ? 1 : 0;

    finalizePacket(pkt);
    seenCache.markSeen(pkt.src_id, pkt.seq);

    if (transmitPacket(pkt))
    {
        if (hw.nvsOk && (txSequence % SEQ_SAVE_STRIDE == 0))
        {
            prefs.putUInt("seq", txSequence);
        }
        Serial.printf("[BUOY %u TX] seq=%lu | Dist=%s | Stage=%s | T=%.1fC P=%.1fhPa | Tilt=%.1fdeg | GPS_bytes=%lu sats=%lu | fault=0x%02X\n",
                      LOCAL_NODE_ID,
                      static_cast<unsigned long>(pkt.seq),
                      isfinite(distanceCm) ? (String(distanceCm, 1) + "cm").c_str() : "N/A",
                      isfinite(waterStageCm) ? (String(waterStageCm, 1) + "cm").c_str() : "N/A",
                      airTempC, pressureHpa, tiltDeg,
                      static_cast<unsigned long>(gpsRxBytesTotal),
                      static_cast<unsigned long>(gpsSatellites),
                      pkt.fault_mask);
    }
}

void emitGatewayJson(const SwarmPacket &pkt, int rssi, float snr, bool isDuplicate)
{
    JsonDocument doc;
    doc["event"] = "rx_telemetry";
    doc["gateway_id"] = LOCAL_NODE_ID;
    doc["rx_ms"] = millis();
    doc["dup"] = isDuplicate;
    doc["src_id"] = pkt.src_id;
    doc["last_hop"] = pkt.last_hop_id;
    doc["hops"] = pkt.hop_count;
    doc["ttl"] = pkt.ttl;
    doc["seq"] = pkt.seq;
    doc["rssi_dbm"] = rssi;
    doc["snr_db"] = serialized(String(snr, 1));
    doc["alert"] = alertLevelToStr(pkt.alert_level);
    doc["fault"] = pkt.fault_mask;
    doc["vbat_mv"] = pkt.vbat_mv;

    if (pkt.dist_mm >= 0)
        doc["dist_cm"] = serialized(String(pkt.dist_mm / 10.0f, 1));
    else
        doc["dist_cm"] = nullptr;
    if (pkt.stage_mm >= 0)
        doc["stage_cm"] = serialized(String(pkt.stage_mm / 10.0f, 1));
    else
        doc["stage_cm"] = nullptr;
    if (pkt.rate_mm_min != INT16_MIN)
        doc["rate_cm_min"] = serialized(String(pkt.rate_mm_min / 10.0f, 2));
    else
        doc["rate_cm_min"] = nullptr;
    if (pkt.temp_c_x10 != INT16_MIN)
        doc["temp_c"] = serialized(String(pkt.temp_c_x10 / 10.0f, 1));
    else
        doc["temp_c"] = nullptr;
    if (pkt.press_pa_div10 > 0)
        doc["press_hpa"] = serialized(String(pkt.press_pa_div10 / 10.0f, 1));
    else
        doc["press_hpa"] = nullptr;
    if (pkt.tilt_deg_x10 != UINT16_MAX)
        doc["tilt_deg"] = serialized(String(pkt.tilt_deg_x10 / 10.0f, 1));
    else
        doc["tilt_deg"] = nullptr;
    if (pkt.motion_mg != UINT16_MAX)
        doc["motion_g"] = serialized(String(pkt.motion_mg / 1000.0f, 3));
    else
        doc["motion_g"] = nullptr;

    doc["gps_ok"] = (pkt.gps_valid == 1);
    doc["sats"] = pkt.sats;
    if (pkt.gps_valid == 1)
    {
        doc["lat"] = serialized(String(pkt.lat_e7 / 1e7, 7));
        doc["lon"] = serialized(String(pkt.lon_e7 / 1e7, 7));
    }
    serializeJson(doc, Serial);
    Serial.println();
}

void processIncomingRadio()
{
    if (!hw.loraOk)
        return;
    int packetSize = LoRa.parsePacket();
    if (!packetSize)
        return;

    int rssi = LoRa.packetRssi();
    float snr = LoRa.packetSnr();

    if (packetSize != static_cast<int>(sizeof(SwarmPacket)))
    {
        while (LoRa.available())
            (void)LoRa.read();
        return;
    }

    SwarmPacket pkt{};
    LoRa.readBytes(reinterpret_cast<uint8_t *>(&pkt), sizeof(SwarmPacket));
    if (!validatePacket(pkt))
        return;

    bool alreadySeen = seenCache.hasSeen(pkt.src_id, pkt.seq);
    if (!alreadySeen)
        seenCache.markSeen(pkt.src_id, pkt.seq);

    if (!IS_BUOY)
    {
        emitGatewayJson(pkt, rssi, snr, alreadySeen);
        digitalWrite(PIN_LED_SAFE, !digitalRead(PIN_LED_SAFE));
        return;
    }

    // Multi-hop CSMA mesh forwarding for unseen packets from peer buoys
    if (!alreadySeen && pkt.src_id != LOCAL_NODE_ID && pkt.ttl > 1)
    {
        SwarmPacket fwd = pkt;
        fwd.last_hop_id = LOCAL_NODE_ID;
        fwd.hop_count = static_cast<uint8_t>(pkt.hop_count + 1);
        fwd.ttl = static_cast<uint8_t>(pkt.ttl - 1);
        finalizePacket(fwd);

        pendingRelayPkt = fwd;
        hasPendingRelay = true;
        relayReleaseMs = millis() + static_cast<uint32_t>(random(40, 220));
    }
}

void servicePendingRelay()
{
    if (!IS_BUOY || !hasPendingRelay)
        return;
    if (static_cast<int32_t>(millis() - relayReleaseMs) >= 0)
    {
        hasPendingRelay = false;
        transmitPacket(pendingRelayPkt);
    }
}

// ============================================================================
//  INTERACTIVE SERIAL CLI (NO REFLASH NEEDED FOR DIAGNOSTICS)
// ============================================================================

void runFullHardwareDiscovery()
{
    Serial.println("\n=======================================================");
    Serial.printf("  %s (ROLE=%d, ID=%u) — SELF-HEALING DIAGNOSTIC\n", NODE_LABEL, NODE_ROLE, LOCAL_NODE_ID);
    Serial.println("=======================================================");
    discoverAndInitLoRa();
    if (IS_BUOY)
    {
        discoverAndInitI2C();
        discoverAndInitUltrasonic();
        discoverAndInitGps();
    }
    runSoftwareLayerAudit();
    Serial.println("=======================================================\n");
}

void handleSerialCommands()
{
    if (!Serial.available())
        return;
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    cmd.toLowerCase();
    if (cmd.isEmpty())
        return;

    if (cmd == "rescan")
    {
        runFullHardwareDiscovery();
    }
    else if (cmd == "gpsraw")
    {
        streamRawGps = !streamRawGps;
        Serial.printf("[CLI] Raw GPS NMEA pass-through: %s\n", streamRawGps ? "ON" : "OFF");
    }
    else if (cmd == "txnow" && IS_BUOY)
    {
        sampleAllSensors();
        buildAndSendOwnTelemetry();
    }
    else if (cmd == "status")
    {
        Serial.printf("[STATUS] LoRa=%s(NSS:%d) | BMP=%s(0x%02X) | IMU=%s(0x%02X) | US=mode:%d(%d/%d) | GPS_bytes=%lu sats=%lu fix=%s | Fault=0x%02X\n",
                      hw.loraOk ? "OK" : "ERR", hw.loraNss,
                      hw.bmpOk ? "OK" : "ERR", hw.bmpAddr,
                      hw.imuOk ? "OK" : "ERR", hw.imuAddr,
                      hw.usMode, hw.usTrig, hw.usEcho,
                      static_cast<unsigned long>(gpsRxBytesTotal),
                      static_cast<unsigned long>(gpsSatellites),
                      gpsFix ? "YES" : "NO",
                      faultFlags);
    }
    else
    {
        Serial.println("[CLI] Commands: status | rescan | gpsraw | txnow");
    }
}

// ============================================================================
//  ARDUINO ENTRY POINTS
// ============================================================================

void setup()
{
    Serial.begin(SERIAL_BAUD);
    delay(600);
    pinMode(PIN_LED_SAFE, OUTPUT);
    digitalWrite(PIN_LED_SAFE, LOW);
    randomSeed(static_cast<uint32_t>(ESP.getEfuseMac()));

    // Emit boot JSON line expected by gateway_logger.py & dashboard.py
    Serial.printf("{\"event\":\"boot\",\"label\":\"%s\",\"role\":%d,\"node_id\":%u,\"pkt_bytes\":%u}\n",
                  NODE_LABEL, NODE_ROLE, LOCAL_NODE_ID, static_cast<unsigned>(sizeof(SwarmPacket)));

    runFullHardwareDiscovery();

    if (!hw.loraOk)
    {
        Serial.println("{\"event\":\"error\",\"msg\":\"LoRa SX1278 init failed\"}");
    }

    lastSensorMs = millis() - SENSOR_INTERVAL_MS;
    lastTxMs = millis() - TELEMETRY_INTERVAL_MS;
}

void loop()
{
    handleSerialCommands();
    processIncomingRadio();
    servicePendingRelay();

    if (!IS_BUOY)
    {
        delay(2);
        return;
    }

    pollGpsNonBlocking();

    uint32_t now = millis();
    if (now - lastSensorMs >= SENSOR_INTERVAL_MS)
    {
        lastSensorMs = now;
        sampleAllSensors();
        digitalWrite(PIN_LED_SAFE, !digitalRead(PIN_LED_SAFE));
    }

    if (now - lastTxMs >= TELEMETRY_INTERVAL_MS)
    {
        lastTxMs = now;
        buildAndSendOwnTelemetry();
    }

    delay(2);
}