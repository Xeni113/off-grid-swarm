/*
 * ============================================================================
 *  OFF-GRID SWARM MESH (BUOY-BOTS) — V3.0 FIELD-READY PRODUCTION FIRMWARE
 *  1. Layer 1: Multi-Strategy Hardware Auto-Discovery (LoRa, I2C, US, GPS)
 *  2. Layer 2: FADCR Dynamic Cost Routing + Priority SOS/ACK Reliability
 *  3. Layer 3: Adaptive Monsoon Power Manager + ESP32 Hardware Watchdog
 *  4. Unified Build Roles: Buoy (1), Anchor Relay (2), Gateway Bridge (0)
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
#include <esp_task_wdt.h>
#include <esp_idf_version.h>
#include <math.h>

// --------------------------- BUILD CONFIGURATION ----------------------------
#ifndef NODE_ROLE
#define NODE_ROLE 1 // 1 = Floating Buoy, 2 = Fixed Anchor Relay, 0 = Gateway Bridge
#endif

#ifndef NODE_ID
#define NODE_ID 1
#endif

#ifndef NODE_LABEL
#define NODE_LABEL "BUOY_01"
#endif

#ifndef MESH_MAX_HOPS
#define MESH_MAX_HOPS 4
#endif

#ifndef SIMULATE_HYDROLOGY
#define SIMULATE_HYDROLOGY 0 // Set to 1 in [env:buoy_sim] for bench stress-testing without sensors
#endif

static constexpr bool IS_GATEWAY = (NODE_ROLE == 0);
static constexpr bool IS_ANCHOR = (NODE_ROLE == 2);
static constexpr uint8_t LOCAL_NODE_ID = static_cast<uint8_t>(NODE_ID);

// --------------------------- RADIO & HYDROLOGY ------------------------------
static constexpr long LORA_FREQUENCY_HZ = 433920000L; // 433.92 MHz ISM (India)
static constexpr int LORA_TX_POWER_DBM = 14;          // Field range margin (up to 17-20 dBm with antenna)
static constexpr long LORA_BANDWIDTH_HZ = 125000L;
static constexpr int LORA_SPREADING_FACTOR = 9;
static constexpr int LORA_CODING_RATE = 5; // 4/5
static constexpr uint8_t LORA_SYNC_WORD = 0x34;

static constexpr float SENSOR_HEIGHT_CM = 100.0f;
static constexpr float WARNING_STAGE_CM = 50.0f;
static constexpr float CRITICAL_STAGE_CM = 70.0f;
static constexpr float INVERSION_TILT_DEG = 75.0f; // Capsized/tamper SOS trigger

static constexpr uint32_t SENSOR_INTERVAL_MS = 2000;
static constexpr uint32_t TELEMETRY_NORMAL_MS = 10000;
static constexpr uint32_t TELEMETRY_POWERSAVE_MS = 30000;
static constexpr uint32_t TELEMETRY_CRITICAL_BAT_MS = 60000;
static constexpr uint32_t BEACON_INTERVAL_MS = 25000;
static constexpr uint32_t SERIAL_BAUD = 115200;
static constexpr uint32_t SEQ_SAVE_STRIDE = 32;
static constexpr uint32_t WDT_TIMEOUT_SEC = 15;

// Battery thresholds (1S Li-ion / LiFePO4 2x divider on GPIO 34)
static constexpr uint16_t VBAT_POWERSAVE_MV = 3450;
static constexpr uint16_t VBAT_CRITICAL_MV = 3250;

// Fixed Bus Pins
static constexpr int PIN_I2C_SDA = 21;
static constexpr int PIN_I2C_SCL = 22;
static constexpr int PIN_LORA_SCK = 18;
static constexpr int PIN_LORA_MISO = 19;
static constexpr int PIN_LORA_MOSI = 23;
static constexpr int PIN_LORA_RST = 14;
static constexpr int PIN_VBAT_ADC = 34;
static constexpr int PIN_LED_SAFE = 25;

// Fault Bitmask
static constexpr uint16_t FAULT_ULTRASONIC = 0x0001;
static constexpr uint16_t FAULT_IMU = 0x0002;
static constexpr uint16_t FAULT_BAROMETER = 0x0004;
static constexpr uint16_t FAULT_GPS = 0x0008;
static constexpr uint16_t FAULT_LORA = 0x0010;
static constexpr uint16_t FAULT_LOW_BAT = 0x0020;

// --------------------------- 48-BYTE V3 BINARY PACKET -----------------------
static constexpr uint8_t SWARM_MAGIC = 0xA5;
static constexpr uint8_t SWARM_PROTO_VER = 0x03;

enum PacketType : uint8_t
{
    PKT_TYPE_TELEMETRY = 0x01,
    PKT_TYPE_SOS = 0x02,
    PKT_TYPE_ACK = 0x03,
    PKT_TYPE_BEACON = 0x04
};

enum AlertLevel : uint8_t
{
    ALERT_NORMAL = 0,
    ALERT_WARNING = 1,
    ALERT_CRITICAL = 2,
    ALERT_SENSOR_ERROR = 3,
    ALERT_SOS = 4
};

#pragma pack(push, 1)
struct SwarmPacket
{
    uint8_t magic;            // 0xA5
    uint8_t version;          // 0x03
    uint8_t pkt_type;         // PacketType
    uint8_t src_id;           // Origin node ID
    uint8_t dst_id;           // 0 = Gateway, 0xFF = Broadcast, or specific node ID (for ACK)
    uint8_t last_hop_id;      // Immediate sender ID
    uint8_t next_hop_id;      // FADCR preferred next-hop relay (0xFF = flood/any)
    uint8_t hop_count;        // Hops traversed
    uint8_t ttl;              // Remaining hops
    uint8_t alert_level;      // AlertLevel
    uint32_t seq;             // Monotonic sequence (or ACKed seq)
    uint16_t fault_mask;      // Bitmask of sensor/power faults
    uint16_t vbat_mv;         // Battery millivolts
    uint16_t route_cost_x100; // FADCR normalized cost [0..1000]
    int16_t dist_mm;          // Ultrasonic distance (-1 if invalid)
    int16_t stage_mm;         // Computed water stage (-1 if invalid)
    int16_t rate_mm_min;      // Rate of rise (INT16_MIN if invalid)
    int16_t temp_c_x10;       // Air temperature (INT16_MIN if invalid)
    uint16_t press_pa_div10;  // Pressure in 0.1 hPa (0 if invalid)
    uint16_t tilt_deg_x10;    // Tilt angle in 0.1 deg (UINT16_MAX if invalid)
    uint16_t motion_mg;       // Wave dynamic acceleration mg (UINT16_MAX if invalid)
    int32_t lat_e7;           // Latitude * 1e7
    int32_t lon_e7;           // Longitude * 1e7
    uint8_t sats;             // GPS satellites
    uint8_t gps_valid;        // 1 = valid fix, 0 = no fix
    uint16_t reserved;        // Reserved for V3 extension; transmitted as zero
    uint16_t crc16;           // CRC-16/CCITT-FALSE
};
#pragma pack(pop)

static_assert(sizeof(SwarmPacket) == 48, "SwarmPacket V3 must be exactly 48 bytes");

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

// --------------------------- FADCR NEIGHBOR TABLE ---------------------------
struct NeighborEntry
{
    bool active = false;
    uint8_t node_id = 0;
    uint8_t role = 1; // 0=Gateway, 2=Anchor, 1=Buoy
    uint8_t hops_to_gw = 99;
    int rssi_dbm = -120;
    float snr_db = -20.0f;
    uint16_t vbat_mv = 3700;
    uint16_t motion_mg = 0;
    float fadcr_cost = 1.0f; // Normalized [0.0 = best, 1.0 = worst]
    uint32_t last_seen_ms = 0;
};

class FadcrRouter
{
public:
    // Normalized Fluid-Aware Dynamic Cost Routing (FADCR) metric:
    // C_ij = w1*LinkLoss + w2*DriftInstability + w3*BatteryDepletion + w4*HopPenalty
    static float computeLinkCost(int rssi, float snr, uint16_t vbatMv, uint16_t motionMg, uint8_t hopsToGw, uint8_t role)
    {
        // 1. Link quality cost [0..1] (RSSI -50..-120 dBm, SNR +10..-15 dB)
        float rssiNorm = constrain((-50.0f - static_cast<float>(rssi)) / 70.0f, 0.0f, 1.0f);
        float snrNorm = constrain((10.0f - snr) / 25.0f, 0.0f, 1.0f);
        float linkCost = 0.65f * rssiNorm + 0.35f * snrNorm;

        // 2. Fluid drift / wave turbulence instability [0..1] (0..500 mg; fixed anchors = 0)
        float driftCost = (role == 0 || role == 2)
                              ? 0.0f
                              : constrain(static_cast<float>(motionMg) / 500.0f, 0.0f, 1.0f);

        // 3. Battery depletion cost [0..1] (4150 mV full -> 3200 mV empty)
        float batCost = (vbatMv == 0)
                            ? 0.25f
                            : constrain((4150.0f - static_cast<float>(vbatMv)) / 950.0f, 0.0f, 1.0f);

        // 4. Hop distance to gateway [0..1]
        float hopCost = constrain(static_cast<float>(hopsToGw) / static_cast<float>(MESH_MAX_HOPS), 0.0f, 1.0f);

        float total = 0.40f * linkCost + 0.25f * driftCost + 0.20f * batCost + 0.15f * hopCost;
        return constrain(total, 0.01f, 1.0f);
    }

    void observePacket(const SwarmPacket &pkt, int rssi, float snr)
    {
        uint8_t sender = pkt.last_hop_id;
        if (sender == LOCAL_NODE_ID)
            return;

        int slot = -1;
        uint32_t oldestMs = UINT32_MAX;
        int oldestSlot = 0;

        for (int i = 0; i < MAX_NEIGHBORS; ++i)
        {
            if (table[i].active && table[i].node_id == sender)
            {
                slot = i;
                break;
            }
            if (!table[i].active && slot == -1)
            {
                slot = i;
            }
            if (table[i].last_seen_ms < oldestMs)
            {
                oldestMs = table[i].last_seen_ms;
                oldestSlot = i;
            }
        }
        if (slot == -1)
            slot = oldestSlot;

        NeighborEntry &e = table[slot];
        e.active = true;
        e.node_id = sender;
        e.role = (sender == 0) ? 0 : ((sender >= 200) ? 2 : 1);
        e.hops_to_gw = (sender == 0) ? 0 : min<uint8_t>(MESH_MAX_HOPS, pkt.hop_count + 1);
        e.rssi_dbm = rssi;
        e.snr_db = snr;
        if (pkt.vbat_mv > 0)
            e.vbat_mv = pkt.vbat_mv;
        if (pkt.motion_mg != UINT16_MAX)
            e.motion_mg = pkt.motion_mg;
        e.last_seen_ms = millis();
        e.fadcr_cost = computeLinkCost(e.rssi_dbm, e.snr_db, e.vbat_mv, e.motion_mg, e.hops_to_gw, e.role);
    }

    uint8_t selectBestNextHop(float &outCost)
    {
        uint32_t now = millis();
        uint8_t bestId = 0xFF; // 0xFF = broadcast/any if no fresh neighbor yet
        float bestCost = 1.0f;

        for (int i = 0; i < MAX_NEIGHBORS; ++i)
        {
            if (!table[i].active)
                continue;
            if (now - table[i].last_seen_ms > NEIGHBOR_TTL_MS)
            {
                table[i].active = false;
                continue;
            }
            // Direct gateway always wins if reachable with decent link
            if (table[i].node_id == 0 && table[i].rssi_dbm > -112)
            {
                outCost = table[i].fadcr_cost;
                return 0;
            }
            if (table[i].fadcr_cost < bestCost)
            {
                bestCost = table[i].fadcr_cost;
                bestId = table[i].node_id;
            }
        }
        outCost = bestCost;
        return bestId;
    }

private:
    static constexpr int MAX_NEIGHBORS = 12;
    static constexpr uint32_t NEIGHBOR_TTL_MS = 90000;
    NeighborEntry table[MAX_NEIGHBORS]{};
};

class SeenCache
{
public:
    bool hasSeen(uint8_t src, uint32_t seq, uint8_t pktType) const
    {
        for (size_t i = 0; i < CAP; ++i)
        {
            if (used[i] && srcIds[i] == src && seqs[i] == seq && types[i] == pktType)
                return true;
        }
        return false;
    }
    void markSeen(uint8_t src, uint32_t seq, uint8_t pktType)
    {
        if (hasSeen(src, seq, pktType))
            return;
        used[idx] = true;
        srcIds[idx] = src;
        seqs[idx] = seq;
        types[idx] = pktType;
        idx = (idx + 1) % CAP;
    }

private:
    static constexpr size_t CAP = 48;
    bool used[CAP]{};
    uint8_t srcIds[CAP]{};
    uint32_t seqs[CAP]{};
    uint8_t types[CAP]{};
    size_t idx = 0;
};

// --------------------------- HARDWARE PROFILE -------------------------------
enum UltrasonicDriverMode : uint8_t
{
    US_MODE_NONE = 0,
    US_MODE_NEWPING = 1,
    US_MODE_DIRECT_ECHO = 2,
    US_MODE_UART_9600 = 3
};

struct HardwareProfile
{
    bool loraOk = false;
    int loraNss = -1;
    int loraDio0 = -1;
    uint32_t i2cClock = 100000;
    bool bmpOk = false;
    uint8_t bmpAddr = 0;
    bool imuOk = false;
    uint8_t imuAddr = 0;
    uint8_t imuWhoAmI = 0;
    UltrasonicDriverMode usMode = US_MODE_NONE;
    int usTrig = -1;
    int usEcho = -1;
    bool gpsUartOk = false;
    int gpsRx = 16;
    int gpsTx = 17;
    uint32_t gpsBaud = 9600;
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
FadcrRouter fadcr;

// --------------------------- TELEMETRY & SOS STATE --------------------------
uint32_t lastSensorMs = 0;
uint32_t lastTxMs = 0;
uint32_t lastBeaconMs = 0;
uint32_t txSequence = 0;
uint16_t faultFlags = 0;

float usTempVal2 = 0.0f;
bool usFilterLocked = false;
uint8_t usMissStreak = 0;
float distanceCm = NAN;
float waterStageCm = NAN;
float previousStageCm = NAN;
uint32_t previousStageMs = 0;
float stageRateCmPerMin = NAN;

float airTempC = NAN;
float pressureHpa = NAN;
float tiltDeg = NAN;
float motionMagnitudeG = NAN;
uint16_t batteryMv = 0;

double latitude = 0.0;
double longitude = 0.0;
bool gpsFix = false;
uint32_t gpsSatellites = 0;
uint32_t gpsRxBytesTotal = 0;
bool streamRawGps = false;

// Pending SOS retransmission state
bool sosActive = false;
uint32_t sosSeq = 0;
uint8_t sosRetriesLeft = 0;
uint32_t sosNextRetryMs = 0;

// Mesh relay queue
bool hasPendingRelay = false;
SwarmPacket pendingRelayPkt{};
uint32_t relayReleaseMs = 0;

// ============================================================================
//  WATCHDOG INIT (COMPATIBLE WITH ESP-IDF 4.x & 5.x)
// ============================================================================
void initHardwareWatchdog()
{
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
    esp_task_wdt_config_t wdt_cfg = {
        .timeout_ms = WDT_TIMEOUT_SEC * 1000U,
        .idle_core_mask = 0,
        .trigger_panic = true};
    esp_task_wdt_reconfigure(&wdt_cfg);
#else
    esp_task_wdt_init(WDT_TIMEOUT_SEC, true);
#endif
    esp_task_wdt_add(nullptr);
}

// ============================================================================
//  LAYER 1: HARDWARE AUTO-DISCOVERY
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
    SPI.transfer(0x42 & 0x7F);
    uint8_t ver = SPI.transfer(0x00);
    digitalWrite(nss, HIGH);
    SPI.endTransaction();
    return ver;
}

bool discoverAndInitLoRa()
{
    const int candidates[3][2] = {{27, 26}, {5, 26}, {5, 2}};
    for (auto &cand : candidates)
    {
        int nss = cand[0], dio0 = cand[1];
        if (probeSx1278RegVersion(nss, PIN_LORA_RST) == 0x12)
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
                Serial.printf("[PASS] SX1278 locked NSS=%d DIO0=%d @ 433.92MHz\n", nss, dio0);
                return true;
            }
        }
    }
    hw.loraOk = false;
    Serial.println("[WARN] SX1278 not detected on SPI.");
    return false;
}

bool initUniversalImuAt(uint8_t addr)
{
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() != 0)
        return false;
    Wire.beginTransmission(addr);
    Wire.write(0x75);
    if (Wire.endTransmission(false) != 0)
        return false;
    if (Wire.requestFrom(addr, (uint8_t)1) != 1)
        return false;
    uint8_t id = Wire.read();

    Wire.beginTransmission(addr);
    Wire.write(0x6B);
    Wire.write(0x00);
    if (Wire.endTransmission() != 0)
        return false;
    delay(20);

    Wire.beginTransmission(addr);
    Wire.write(0x1C);
    Wire.write(0x08); // +-4G
    Wire.endTransmission();

    hw.imuOk = true;
    hw.imuAddr = addr;
    hw.imuWhoAmI = id;
    return true;
}

void discoverAndInitI2C()
{
    hw.bmpOk = false;
    hw.imuOk = false;
    for (uint32_t clk : {100000UL, 50000UL})
    {
        Wire.end();
        delay(10);
        Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
        Wire.setClock(clk);
        int found = 0;
        for (uint8_t addr = 1; addr < 127; addr++)
        {
            Wire.beginTransmission(addr);
            if (Wire.endTransmission() == 0)
                found++;
        }
        if (found > 0)
        {
            hw.i2cClock = clk;
            break;
        }
    }

    for (uint8_t addr : {0x76, 0x77})
    {
        if (bmp.begin(addr))
        {
            bmp.setSampling(Adafruit_BMP280::MODE_NORMAL, Adafruit_BMP280::SAMPLING_X2,
                            Adafruit_BMP280::SAMPLING_X16, Adafruit_BMP280::FILTER_X16,
                            Adafruit_BMP280::STANDBY_MS_500);
            hw.bmpOk = true;
            hw.bmpAddr = addr;
            Serial.printf("[PASS] BMP280 @ 0x%02X\n", addr);
            break;
        }
    }
    for (uint8_t addr : {0x68, 0x69})
    {
        if (initUniversalImuAt(addr))
        {
            Serial.printf("[PASS] IMU @ 0x%02X (ID=0x%02X)\n", addr, hw.imuWhoAmI);
            break;
        }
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
    float cm = ((micros() - tStart) * 0.0343f) / 2.0f;
    return (cm >= 18.0f && cm <= 400.0f) ? cm : -1.0f;
}

float probeUartUltrasonicCm(int rxPin, int txPin)
{
    USSerial.end();
    USSerial.begin(9600, SERIAL_8N1, rxPin, txPin);
    uint32_t t0 = millis();
    uint8_t buf[4];
    int idx = 0;
    while (millis() - t0 < 220)
    {
        while (USSerial.available())
        {
            uint8_t b = USSerial.read();
            if (idx == 0 && b != 0xFF)
                continue;
            buf[idx++] = b;
            if (idx == 4)
            {
                if (((buf[0] + buf[1] + buf[2]) & 0xFF) == buf[3])
                {
                    float cm = ((static_cast<uint16_t>(buf[1]) << 8) | buf[2]) / 10.0f;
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
    if (sonarPtr != nullptr)
    {
        delete sonarPtr;
        sonarPtr = nullptr;
    }
    hw.usMode = US_MODE_NONE;
    const int pinPairs[2][2] = {{4, 2}, {32, 33}};

    for (auto &pair : pinPairs)
    {
        NewPing *cand = new NewPing(pair[0], pair[1], 400);
        delay(30);
        unsigned int uS = cand->ping_median(5);
        float cm = (uS / 2.0f) * 0.0343f;
        if (uS > 0 && cm >= 18.0f && cm <= 400.0f)
        {
            sonarPtr = cand;
            hw.usMode = US_MODE_NEWPING;
            hw.usTrig = pair[0];
            hw.usEcho = pair[1];
            Serial.printf("[PASS] NewPing US TRIG=%d ECHO=%d (%.1fcm)\n", pair[0], pair[1], cm);
            return;
        }
        delete cand;
    }

    for (auto &pair : pinPairs)
    {
        float cm = directEdgePingCm(pair[0], pair[1]);
        if (cm > 0)
        {
            hw.usMode = US_MODE_DIRECT_ECHO;
            hw.usTrig = pair[0];
            hw.usEcho = pair[1];
            Serial.printf("[PASS] Direct US TRIG=%d ECHO=%d (%.1fcm)\n", pair[0], pair[1], cm);
            return;
        }
    }

    for (auto &pair : pinPairs)
    {
        float cm = probeUartUltrasonicCm(pair[1], pair[0]);
        if (cm > 0)
        {
            hw.usMode = US_MODE_UART_9600;
            hw.usTrig = pair[0];
            hw.usEcho = pair[1];
            Serial.printf("[PASS] UART US RX=%d TX=%d (%.1fcm)\n", pair[1], pair[0], cm);
            return;
        }
    }

    hw.usMode = US_MODE_NEWPING;
    hw.usTrig = 4;
    hw.usEcho = 2;
    sonarPtr = new NewPing(4, 2, 400);
}

void discoverAndInitGps()
{
    const int pairs[2][2] = {{16, 17}, {17, 16}};
    const uint32_t bauds[2] = {9600, 38400};
    for (auto &pair : pairs)
    {
        for (uint32_t b : bauds)
        {
            GPSSerial.end();
            GPSSerial.setRxBufferSize(512);
            GPSSerial.begin(b, SERIAL_8N1, pair[0], pair[1]);
            uint32_t t0 = millis();
            while (millis() - t0 < 900)
            {
                while (GPSSerial.available())
                {
                    char c = static_cast<char>(GPSSerial.read());
                    gpsRxBytesTotal++;
                    if (c == '$')
                        hw.gpsUartOk = true;
                    gps.encode(c);
                }
            }
            if (hw.gpsUartOk)
            {
                hw.gpsRx = pair[0];
                hw.gpsTx = pair[1];
                hw.gpsBaud = b;
                Serial.printf("[PASS] GPS NMEA RX=%d TX=%d @ %lu\n", pair[0], pair[1], (unsigned long)b);
                return;
            }
        }
    }
    GPSSerial.end();
    GPSSerial.setRxBufferSize(512);
    GPSSerial.begin(9600, SERIAL_8N1, 16, 17);
    hw.gpsRx = 16;
    hw.gpsTx = 17;
    hw.gpsBaud = 9600;
}

// ============================================================================
//  SENSOR & HYDROLOGY SAMPLING (REAL OR SIMULATED)
// ============================================================================
float readFilteredUltrasonicCm()
{
    float rawCm = NAN;
    if (hw.usMode == US_MODE_NEWPING && sonarPtr != nullptr)
    {
        unsigned int uS = sonarPtr->ping_median(10);
        if (uS > 0)
        {
            float d = (uS / 2.0f) * 0.0343f;
            if (d >= 18.0f && d <= 400.0f)
                rawCm = d;
        }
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
            }
        }
    }
    else if (hw.usMode == US_MODE_DIRECT_ECHO)
    {
        rawCm = directEdgePingCm(hw.usTrig, hw.usEcho);
        if (rawCm <= 0)
            rawCm = NAN;
    }
    else if (hw.usMode == US_MODE_UART_9600)
    {
        rawCm = probeUartUltrasonicCm(hw.usEcho, hw.usTrig);
        if (rawCm <= 0)
            rawCm = NAN;
    }

    if (!isfinite(rawCm))
        return NAN;
    if (!usFilterLocked)
    {
        usTempVal2 = rawCm;
        usFilterLocked = true;
    }
    else if (fabsf(rawCm - usTempVal2) > 60.0f)
        usTempVal2 = (rawCm * 0.02f) + (usTempVal2 * 0.98f);
    else
        usTempVal2 = (rawCm * 0.40f) + (usTempVal2 * 0.60f);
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
        if (c == '$')
            hw.gpsUartOk = true;
        if (streamRawGps)
            Serial.write(c);
        gps.encode(c);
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

AlertLevel computeAlertLevel(float stage, float tilt, uint16_t faults)
{
    if (sosActive)
        return ALERT_SOS;
    if (isfinite(tilt) && tilt >= INVERSION_TILT_DEG)
        return ALERT_CRITICAL;
    if (isfinite(stage))
    {
        if (stage >= CRITICAL_STAGE_CM)
            return ALERT_CRITICAL;
        if (stage >= WARNING_STAGE_CM)
            return ALERT_WARNING;
        return ALERT_NORMAL;
    }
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
    case ALERT_SOS:
        return "SOS_EMERGENCY";
    default:
        return "SENSOR_ERROR";
    }
}

void sampleAllSensors()
{
#if SIMULATE_HYDROLOGY == 1
    // Realistic Brahmaputra flood-surge simulation curve for bench/CI testing
    float tSec = millis() / 1000.0f;
    waterStageCm = 42.0f + 34.0f * (0.5f + 0.5f * sinf(tSec * 0.04f));
    distanceCm = max(20.0f, SENSOR_HEIGHT_CM - waterStageCm);
    stageRateCmPerMin = 1.36f * cosf(tSec * 0.04f) * 60.0f;
    airTempC = 27.4f + 0.6f * sinf(tSec * 0.01f);
    pressureHpa = 1004.2f - (waterStageCm * 0.05f);
    tiltDeg = 6.5f + 4.0f * fabsf(sinf(tSec * 0.15f));
    motionMagnitudeG = 0.08f + 0.05f * fabsf(cosf(tSec * 0.22f));
    batteryMv = 3920;
    latitude = 26.185200 + 0.00015 * sinf(tSec * 0.005f) + (LOCAL_NODE_ID * 0.0012);
    longitude = 91.745800 + 0.00015 * cosf(tSec * 0.005f) + (LOCAL_NODE_ID * 0.0015);
    gpsFix = true;
    gpsSatellites = 9;
    faultFlags = hw.loraOk ? 0 : FAULT_LORA;
    return;
#else
    pollGpsNonBlocking();
    faultFlags = 0;
    batteryMv = readBatteryMv();
    if (batteryMv > 0 && batteryMv < VBAT_POWERSAVE_MV)
        faultFlags |= FAULT_LOW_BAT;

    float dCm = readFilteredUltrasonicCm();
    if (isfinite(dCm))
    {
        usMissStreak = 0;
        distanceCm = dCm;
        waterStageCm = max(0.0f, SENSOR_HEIGHT_CM - distanceCm);
    }
    else if (++usMissStreak > 3)
    {
        distanceCm = waterStageCm = NAN;
        faultFlags |= FAULT_ULTRASONIC;
    }

    if (hw.bmpOk)
    {
        airTempC = bmp.readTemperature();
        pressureHpa = bmp.readPressure() / 100.0f;
        if (!isfinite(airTempC) || !isfinite(pressureHpa) || pressureHpa < 300.0f || pressureHpa > 1200.0f)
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

    if (!gpsFix)
        faultFlags |= FAULT_GPS;
    if (!hw.loraOk)
        faultFlags |= FAULT_LORA;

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
#endif
}

// ============================================================================
//  LAYER 3: FADCR TX, SOS/ACK RELIABILITY & GATEWAY JSON BRIDGE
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

void populatePacketSensors(SwarmPacket &pkt, uint8_t pktType, uint8_t dstId, uint32_t seqNum)
{
    float routeCost = 1.0f;
    uint8_t nextHop = fadcr.selectBestNextHop(routeCost);

    pkt.magic = SWARM_MAGIC;
    pkt.version = SWARM_PROTO_VER;
    pkt.pkt_type = pktType;
    pkt.src_id = LOCAL_NODE_ID;
    pkt.dst_id = dstId;
    pkt.last_hop_id = LOCAL_NODE_ID;
    pkt.next_hop_id = nextHop;
    pkt.hop_count = 0;
    pkt.ttl = MESH_MAX_HOPS;
    pkt.alert_level = static_cast<uint8_t>(computeAlertLevel(waterStageCm, tiltDeg, faultFlags));
    pkt.seq = seqNum;
    pkt.fault_mask = faultFlags;
    pkt.vbat_mv = batteryMv;
    pkt.route_cost_x100 = static_cast<uint16_t>(lroundf(routeCost * 1000.0f));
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
}

void triggerSosEmergency()
{
    sosActive = true;
    sosSeq = txSequence++;
    sosRetriesLeft = 3;
    sosNextRetryMs = millis();
    Serial.printf("[SOS] Emergency triggered! seq=%lu\n", (unsigned long)sosSeq);
}

void serviceSosRetransmit()
{
    if (IS_GATEWAY || !sosActive || sosRetriesLeft == 0)
        return;
    if (static_cast<int32_t>(millis() - sosNextRetryMs) >= 0)
    {
        SwarmPacket pkt{};
        populatePacketSensors(pkt, PKT_TYPE_SOS, 0, sosSeq);
        seenCache.markSeen(pkt.src_id, pkt.seq, pkt.pkt_type);
        transmitPacket(pkt);
        sosRetriesLeft--;
        sosNextRetryMs = millis() + 2500;
        Serial.printf("[SOS TX] seq=%lu retries_left=%u next_hop=%u cost=%.3f\n",
                      (unsigned long)sosSeq, sosRetriesLeft, pkt.next_hop_id, pkt.route_cost_x100 / 1000.0f);
    }
}

void buildAndSendOwnTelemetry(uint8_t pktType = PKT_TYPE_TELEMETRY)
{
    SwarmPacket pkt{};
    uint32_t seq = txSequence++;
    populatePacketSensors(pkt, pktType, 0, seq);
    seenCache.markSeen(pkt.src_id, pkt.seq, pkt.pkt_type);

    if (transmitPacket(pkt))
    {
        if (hw.nvsOk && (txSequence % SEQ_SAVE_STRIDE == 0))
            prefs.putUInt("seq", txSequence);
        Serial.printf("[%s TX] type=%u seq=%lu next_hop=%u cost=%.3f stage=%s fault=0x%02X\n",
                      NODE_LABEL, pktType, (unsigned long)pkt.seq, pkt.next_hop_id,
                      pkt.route_cost_x100 / 1000.0f,
                      isfinite(waterStageCm) ? (String(waterStageCm, 1) + "cm").c_str() : "N/A",
                      pkt.fault_mask);
    }
}

void emitGatewayJson(const SwarmPacket &pkt, int rssi, float snr, bool isDuplicate)
{
    JsonDocument doc;
    doc["event"] = (pkt.pkt_type == PKT_TYPE_SOS) ? "rx_sos" : "rx_telemetry";
    doc["pkt_type"] = pkt.pkt_type;
    doc["gateway_id"] = LOCAL_NODE_ID;
    doc["rx_ms"] = millis();
    doc["dup"] = isDuplicate;
    doc["src_id"] = pkt.src_id;
    doc["dst_id"] = pkt.dst_id;
    doc["last_hop"] = pkt.last_hop_id;
    doc["next_hop"] = pkt.next_hop_id;
    doc["hops"] = pkt.hop_count;
    doc["ttl"] = pkt.ttl;
    doc["seq"] = pkt.seq;
    doc["rssi_dbm"] = rssi;
    doc["snr_db"] = serialized(String(snr, 1));
    doc["fadcr_cost"] = serialized(String(pkt.route_cost_x100 / 1000.0f, 3));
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

void sendGatewayAck(const SwarmPacket &sosPkt)
{
    SwarmPacket ack{};
    ack.magic = SWARM_MAGIC;
    ack.version = SWARM_PROTO_VER;
    ack.pkt_type = PKT_TYPE_ACK;
    ack.src_id = LOCAL_NODE_ID;
    ack.dst_id = sosPkt.src_id;
    ack.last_hop_id = LOCAL_NODE_ID;
    ack.next_hop_id = sosPkt.last_hop_id;
    ack.hop_count = 0;
    ack.ttl = MESH_MAX_HOPS;
    ack.seq = sosPkt.seq;
    finalizePacket(ack);
    delay(25);
    transmitPacket(ack);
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

    // Update FADCR neighbor cost table from every valid overheard packet
    fadcr.observePacket(pkt, rssi, snr);

    // Handle ACK directed to this node
    if (pkt.pkt_type == PKT_TYPE_ACK && pkt.dst_id == LOCAL_NODE_ID && pkt.seq == sosSeq)
    {
        sosActive = false;
        sosRetriesLeft = 0;
        Serial.printf("[SOS ACKED] Gateway confirmed SOS seq=%lu (RSSI=%d)\n", (unsigned long)sosSeq, rssi);
        return;
    }

    bool alreadySeen = seenCache.hasSeen(pkt.src_id, pkt.seq, pkt.pkt_type);
    if (!alreadySeen)
        seenCache.markSeen(pkt.src_id, pkt.seq, pkt.pkt_type);

    if (IS_GATEWAY)
    {
        emitGatewayJson(pkt, rssi, snr, alreadySeen);
        if (pkt.pkt_type == PKT_TYPE_SOS)
            sendGatewayAck(pkt);
        digitalWrite(PIN_LED_SAFE, !digitalRead(PIN_LED_SAFE));
        return;
    }

    // Multi-hop FADCR CSMA forwarding for unseen packets
    if (!alreadySeen && pkt.src_id != LOCAL_NODE_ID && pkt.ttl > 1)
    {
        // Priority: SOS packets and packets explicitly addressed to this node relay faster
        bool isPreferred = (pkt.next_hop_id == LOCAL_NODE_ID || pkt.next_hop_id == 0xFF || IS_ANCHOR);
        uint32_t backoffMs = (pkt.pkt_type == PKT_TYPE_SOS)
                                 ? static_cast<uint32_t>(random(15, 65))
                                 : (isPreferred ? static_cast<uint32_t>(random(35, 130))
                                                : static_cast<uint32_t>(random(160, 340)));

        float nextCost = 1.0f;
        uint8_t nextHop = fadcr.selectBestNextHop(nextCost);

        SwarmPacket fwd = pkt;
        fwd.last_hop_id = LOCAL_NODE_ID;
        fwd.next_hop_id = nextHop;
        fwd.hop_count = static_cast<uint8_t>(pkt.hop_count + 1);
        fwd.ttl = static_cast<uint8_t>(pkt.ttl - 1);
        fwd.route_cost_x100 = static_cast<uint16_t>(lroundf(nextCost * 1000.0f));
        finalizePacket(fwd);

        pendingRelayPkt = fwd;
        hasPendingRelay = true;
        relayReleaseMs = millis() + backoffMs;
    }
}

void servicePendingRelay()
{
    if (IS_GATEWAY || !hasPendingRelay)
        return;
    if (static_cast<int32_t>(millis() - relayReleaseMs) >= 0)
    {
        hasPendingRelay = false;
        transmitPacket(pendingRelayPkt);
    }
}

uint32_t currentTelemetryIntervalMs()
{
    if (batteryMv > 0 && batteryMv < VBAT_CRITICAL_MV)
        return TELEMETRY_CRITICAL_BAT_MS;
    if (batteryMv > 0 && batteryMv < VBAT_POWERSAVE_MV)
        return TELEMETRY_POWERSAVE_MS;
    return TELEMETRY_NORMAL_MS;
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

    if (cmd == "gpsraw")
    {
        streamRawGps = !streamRawGps;
        Serial.printf("[CLI] Raw GPS: %s\n", streamRawGps ? "ON" : "OFF");
    }
    else if (cmd == "txnow" && !IS_GATEWAY)
    {
        sampleAllSensors();
        buildAndSendOwnTelemetry(PKT_TYPE_TELEMETRY);
    }
    else if (cmd == "sos" && !IS_GATEWAY)
    {
        sampleAllSensors();
        triggerSosEmergency();
    }
    else if (cmd == "status")
    {
        float c = 1.0f;
        uint8_t nh = fadcr.selectBestNextHop(c);
        Serial.printf("[STATUS] %s LoRa=%s BMP=%s IMU=%s US=%d(%d/%d) GPS=%lu/%lu NextHop=%u(cost=%.3f) Fault=0x%02X\n",
                      NODE_LABEL, hw.loraOk ? "OK" : "ERR", hw.bmpOk ? "OK" : "ERR", hw.imuOk ? "OK" : "ERR",
                      hw.usMode, hw.usTrig, hw.usEcho, (unsigned long)gpsRxBytesTotal, (unsigned long)gpsSatellites,
                      nh, c, faultFlags);
    }
}

// ============================================================================
//  ARDUINO ENTRY POINTS
// ============================================================================
void setup()
{
    Serial.begin(SERIAL_BAUD);
    delay(400);
    pinMode(PIN_LED_SAFE, OUTPUT);
    digitalWrite(PIN_LED_SAFE, LOW);
    randomSeed(static_cast<uint32_t>(ESP.getEfuseMac()));

    Serial.printf("{\"event\":\"boot\",\"label\":\"%s\",\"role\":%d,\"node_id\":%u,\"pkt_bytes\":%u,\"sim\":%d}\n",
                  NODE_LABEL, NODE_ROLE, LOCAL_NODE_ID, (unsigned)sizeof(SwarmPacket), SIMULATE_HYDROLOGY);

    discoverAndInitLoRa();
    if (!IS_GATEWAY && SIMULATE_HYDROLOGY == 0)
    {
        discoverAndInitI2C();
        discoverAndInitUltrasonic();
        discoverAndInitGps();
    }

    hw.nvsOk = prefs.begin("swarm_v3", false);
    if (hw.nvsOk)
    {
        txSequence = prefs.getUInt("seq", 0) + SEQ_SAVE_STRIDE;
        prefs.putUInt("seq", txSequence);
    }

    initHardwareWatchdog();

    lastSensorMs = millis() - SENSOR_INTERVAL_MS;
    lastTxMs = millis() - TELEMETRY_NORMAL_MS;
    lastBeaconMs = millis();
}

void loop()
{
    esp_task_wdt_reset();
    handleSerialCommands();
    processIncomingRadio();
    servicePendingRelay();

    if (IS_GATEWAY)
    {
        // Gateway emits periodic route beacons so buoys discover hop-0 cost immediately
        if (millis() - lastBeaconMs >= BEACON_INTERVAL_MS)
        {
            lastBeaconMs = millis();
            buildAndSendOwnTelemetry(PKT_TYPE_BEACON);
        }
        delay(2);
        return;
    }

    if (SIMULATE_HYDROLOGY == 0)
        pollGpsNonBlocking();
    serviceSosRetransmit();

    uint32_t now = millis();
    if (now - lastSensorMs >= SENSOR_INTERVAL_MS)
    {
        lastSensorMs = now;
        sampleAllSensors();
        digitalWrite(PIN_LED_SAFE, !digitalRead(PIN_LED_SAFE));
    }

    if (now - lastTxMs >= currentTelemetryIntervalMs())
    {
        lastTxMs = now;
        buildAndSendOwnTelemetry(PKT_TYPE_TELEMETRY);
    }

    delay(2);
}