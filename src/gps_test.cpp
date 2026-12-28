#include <Arduino.h>
#include <TinyGPSPlus.h>

TinyGPSPlus gps;
HardwareSerial GPSSerial(1);

int activeRx = 16;
int activeTx = 17;
uint32_t activeBaud = 9600;
bool showRaw = false;
uint32_t totalBytes = 0;
String ubxVersionInfo = "Not queried yet";

void printEsp32SystemInfo() {
    uint64_t mac = ESP.getEfuseMac();
    Serial.println("\n=======================================================");
    Serial.println("  1. ESP32 MICROCONTROLLER & ENVIRONMENT REPORT");
    Serial.println("=======================================================");
    Serial.printf("  Chip Model     : %s (Rev %d, %d Cores @ %lu MHz)\n",
                  ESP.getChipModel(), ESP.getChipRevision(),
                  ESP.getChipCores(), (unsigned long)ESP.getCpuFreqMHz());
    Serial.printf("  Flash / Heap   : %lu MB Flash | %lu KB Free Heap\n",
                  (unsigned long)(ESP.getFlashChipSize() / (1024 * 1024)),
                  (unsigned long)(ESP.getFreeHeap() / 1024));
    Serial.printf("  eFuse MAC      : %04X%08X\n",
                  (uint16_t)(mac >> 32), (uint32_t)mac);
    Serial.println("  Project Pins   : GPS_RX=GPIO16 (<-GPS TX), GPS_TX=GPIO17 (->GPS RX)");
    Serial.println("                   I2C_SDA=GPIO21, I2C_SCL=GPIO22, US=32/33, LORA_NSS=27");
}

void queryUbloxModelInfo() {
    // Poll UBX-MON-VER (0x0A 0x04) to read u-blox chip/firmware string directly
    const uint8_t pollMonVer[] = {0xB5, 0x62, 0x0A, 0x04, 0x00, 0x00, 0x0E, 0x34};
    while (GPSSerial.available()) GPSSerial.read();
    GPSSerial.write(pollMonVer, sizeof(pollMonVer));

    uint8_t buf[160];
    size_t idx = 0;
    uint32_t t0 = millis();
    while (millis() - t0 < 600 && idx < sizeof(buf)) {
        while (GPSSerial.available() && idx < sizeof(buf)) {
            buf[idx++] = (uint8_t)GPSSerial.read();
            totalBytes++;
        }
    }

    // Look for UBX-MON-VER header (0xB5 0x62 0x0A 0x04)
    for (size_t i = 0; i + 46 < idx; i++) {
        if (buf[i] == 0xB5 && buf[i+1] == 0x62 && buf[i+2] == 0x0A && buf[i+3] == 0x04) {
            char swVer[31] = {0};
            char hwVer[11] = {0};
            memcpy(swVer, &buf[i + 6], 30);
            memcpy(hwVer, &buf[i + 36], 10);
            ubxVersionInfo = String("HW=") + hwVer + " | SW=" + swVer;
            return;
        }
    }
    ubxVersionInfo = "NMEA-only response (TX->RX ok; RX->TX optional)";
}

bool probeUart(int rxPin, int txPin, uint32_t baud, uint32_t listenMs) {
    GPSSerial.end();
    GPSSerial.setRxBufferSize(1024);
    GPSSerial.begin(baud, SERIAL_8N1, rxPin, txPin);

    uint32_t bytes = 0, dollars = 0;
    uint32_t startPass = gps.passedChecksum();
    uint32_t t0 = millis();

    while (millis() - t0 < listenMs) {
        while (GPSSerial.available()) {
            char c = (char)GPSSerial.read();
            bytes++;
            totalBytes++;
            if (c == '$') dollars++;
            gps.encode(c);
        }
        delay(1);
    }

    uint32_t valid = gps.passedChecksum() - startPass;
    Serial.printf("  [PROBE] RX=%d TX=%d @ %6lu baud -> bytes=%4lu, '$'=%2lu, valid_nmea=%2lu\n",
                  rxPin, txPin, (unsigned long)baud,
                  (unsigned long)bytes, (unsigned long)dollars, (unsigned long)valid);
    return (valid > 0 || (dollars >= 2 && bytes > 25));
}

void autoDiscoverGps() {
    Serial.println("\n=======================================================");
    Serial.println("  2. GPS AUTO-DISCOVERY (PINS, BAUD & MODULE ID)");
    Serial.println("=======================================================");

    const int pairs[2][2] = {{16, 17}, {17, 16}};
    const uint32_t bauds[] = {9600, 38400, 4800, 115200};

    for (auto &p : pairs) {
        for (uint32_t b : bauds) {
            if (probeUart(p[0], p[1], b, 1300)) {
                activeRx = p[0];
                activeTx = p[1];
                activeBaud = b;
                queryUbloxModelInfo();

                Serial.println("\n  [PASS] GPS MODULE LOCKED & VERIFIED!");
                Serial.printf("  Active Wiring  : ESP32 RX=GPIO %d | ESP32 TX=GPIO %d @ %lu baud\n",
                              activeRx, activeTx, (unsigned long)activeBaud);
                Serial.printf("  Module Info    : %s\n", ubxVersionInfo.c_str());
                if (activeRx == 17) {
                    Serial.println("  [ACTION NEEDED]: Swap your TX/RX wires so GPS TX goes to GPIO 16.");
                }
                return;
            }
        }
    }

    activeRx = 16; activeTx = 17; activeBaud = 9600;
    GPSSerial.end();
    GPSSerial.setRxBufferSize(1024);
    GPSSerial.begin(9600, SERIAL_8N1, 16, 17);
    Serial.println("\n  [FAIL] 0 NMEA sentences received across all pins/bauds.");
    Serial.println("  Check: 1) GPS power LED ON (VCC->3V3/VIN, GND->GND)  2) GPS TX -> ESP32 GPIO 16");
}

void setup() {
    Serial.begin(115200);
    delay(800);
    printEsp32SystemInfo();
    autoDiscoverGps();
    Serial.println("\n--- LIVE TELEMETRY (Type 'raw' for NMEA text, 'scan' to re-probe) ---");
}

void loop() {
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();
        if (cmd.equalsIgnoreCase("raw")) {
            showRaw = !showRaw;
            Serial.printf("[CMD] Raw NMEA = %s\n", showRaw ? "ON" : "OFF");
        } else if (cmd.equalsIgnoreCase("scan")) {
            autoDiscoverGps();
        }
    }

    while (GPSSerial.available()) {
        char c = (char)GPSSerial.read();
        totalBytes++;
        if (showRaw) Serial.write(c);
        gps.encode(c);
    }

    static uint32_t lastMs = 0;
    if (!showRaw && millis() - lastMs >= 2000) {
        lastMs = millis();
        bool fix = gps.location.isValid() && gps.location.age() < 5000;
        Serial.printf("[GPS RX=%d@%lu] bytes=%lu | NMEA_OK=%lu | Err=%lu | Sats=%lu | HDOP=%.1f | Fix=%s",
                      activeRx, (unsigned long)activeBaud,
                      (unsigned long)totalBytes,
                      (unsigned long)gps.passedChecksum(),
                      (unsigned long)gps.failedChecksum(),
                      gps.satellites.isValid() ? gps.satellites.value() : 0UL,
                      gps.hdop.isValid() ? gps.hdop.hdop() : 99.9,
                      fix ? "YES" : "NO");
        if (fix) {
            Serial.printf(" -> Lat=%.6f, Lon=%.6f, Alt=%.1fm",
                          gps.location.lat(), gps.location.lng(), gps.altitude.meters());
        }
        Serial.println();
    }
}