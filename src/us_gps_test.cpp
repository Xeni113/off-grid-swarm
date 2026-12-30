#include <Arduino.h>
#include <TinyGPSPlus.h>

TinyGPSPlus gps;
HardwareSerial GPSSerial(1);
HardwareSerial USSerial(2);

enum UsMode { US_NONE = 0, US_TRIG_32_33, US_TRIG_4_2, US_UART_32_33 };
UsMode activeUsMode = US_NONE;

int activeGpsRx = 16;
int activeGpsTx = 17;
uint32_t activeGpsBaud = 9600;
uint32_t totalGpsBytes = 0;
bool showRawNmea = false;

// -------------------- ULTRASONIC PROBES --------------------
float pingPulseCm(int trig, int echo) {
    pinMode(trig, OUTPUT);
    pinMode(echo, INPUT);
    digitalWrite(trig, LOW);
    delayMicroseconds(4);
    digitalWrite(trig, HIGH);
    delayMicroseconds(10);
    digitalWrite(trig, LOW);

    unsigned long us = pulseIn(echo, HIGH, 35000UL);
    if (us == 0) return -1.0f;
    float cm = (us * 0.0343f) / 2.0f;
    return (cm >= 18.0f && cm <= 450.0f) ? cm : -1.0f;
}

float readUartSr04mCm(int rxPin, int txPin) {
    USSerial.begin(9600, SERIAL_8N1, rxPin, txPin);
    while (USSerial.available()) USSerial.read();
    USSerial.write((uint8_t)0x55); // Trigger frame for SR04M-2 UART mode
    uint32_t t0 = millis();
    uint8_t buf[4];
    int idx = 0;
    while (millis() - t0 < 120 && idx < 4) {
        if (USSerial.available()) {
            uint8_t b = (uint8_t)USSerial.read();
            if (idx == 0 && b != 0xFF) continue;
            buf[idx++] = b;
        }
    }
    USSerial.end();
    if (idx == 4) {
        uint8_t sum = (buf[0] + buf[1] + buf[2]) & 0xFF;
        if (sum == buf[3]) {
            uint16_t mm = ((uint16_t)buf[1] << 8) | buf[2];
            float cm = mm / 10.0f;
            if (cm >= 18.0f && cm <= 450.0f) return cm;
        }
    }
    return -1.0f;
}

void detectUltrasonic() {
    Serial.println("\n[1/2] PROBING ULTRASONIC (JSN-SR04T / SR04M-2)...");
    for (int i = 0; i < 5; i++) {
        float d = pingPulseCm(32, 33);
        if (d > 0) {
            activeUsMode = US_TRIG_32_33;
            Serial.printf("  [PASS] Pulse mode active on TRIG=32, ECHO=33 (%.1f cm)\n", d);
            return;
        }
        delay(45);
    }
    for (int i = 0; i < 5; i++) {
        float d = pingPulseCm(4, 2);
        if (d > 0) {
            activeUsMode = US_TRIG_4_2;
            Serial.printf("  [PASS] Pulse mode active on TRIG=4, ECHO=2 (%.1f cm)\n", d);
            return;
        }
        delay(45);
    }
    for (int i = 0; i < 3; i++) {
        float d = readUartSr04mCm(33, 32);
        if (d > 0) {
            activeUsMode = US_UART_32_33;
            Serial.printf("  [PASS] SR04M-2 UART mode active on RX=33, TX=32 (%.1f cm)\n", d);
            return;
        }
    }
    Serial.println("  [FAIL] No ultrasonic response on (32,33), (4,2), or UART.");
    Serial.println("         Check: 1) VCC -> 5V (VIN), not 3V3   2) Shared GND   3) Target 30-100 cm away");
}

float readActiveUltrasonicCm() {
    if (activeUsMode == US_TRIG_32_33) return pingPulseCm(32, 33);
    if (activeUsMode == US_TRIG_4_2)   return pingPulseCm(4, 2);
    if (activeUsMode == US_UART_32_33) return readUartSr04mCm(33, 32);

    // Keep scanning in live loop in case user adjusts wiring/target while running
    float d = pingPulseCm(32, 33);
    if (d > 0) { activeUsMode = US_TRIG_32_33; return d; }
    d = pingPulseCm(4, 2);
    if (d > 0) { activeUsMode = US_TRIG_4_2; return d; }
    return -1.0f;
}

// -------------------- NEO-6M GPS PROBES --------------------
bool probeGpsUart(int rxPin, int txPin, uint32_t baud) {
    GPSSerial.end();
    GPSSerial.setRxBufferSize(1024);
    GPSSerial.begin(baud, SERIAL_8N1, rxPin, txPin);

    uint32_t bytes = 0, dollars = 0;
    uint32_t startValid = gps.passedChecksum();
    uint32_t t0 = millis();

    while (millis() - t0 < 1300) {
        while (GPSSerial.available()) {
            char c = (char)GPSSerial.read();
            bytes++;
            totalGpsBytes++;
            if (c == '$') dollars++;
            gps.encode(c);
        }
        delay(1);
    }

    uint32_t valid = gps.passedChecksum() - startValid;
    Serial.printf("  [PROBE] RX=%d, TX=%d @ %6lu baud -> bytes=%4lu, '$'=%2lu, valid_nmea=%2lu\n",
                  rxPin, txPin, (unsigned long)baud,
                  (unsigned long)bytes, (unsigned long)dollars, (unsigned long)valid);
    return valid > 0;
}

void detectGps() {
    Serial.println("\n[2/2] PROBING NEO-6M GPS (UART1)...");
    const int pairs[2][2] = {{16, 17}, {17, 16}};
    const uint32_t bauds[] = {9600, 38400, 4800, 115200};

    for (auto &p : pairs) {
        for (uint32_t b : bauds) {
            if (probeGpsUart(p[0], p[1], b)) {
                activeGpsRx = p[0];
                activeGpsTx = p[1];
                activeGpsBaud = b;
                Serial.printf("  [PASS] NEO-6M NMEA stream locked on ESP32 RX=%d, TX=%d @ %lu baud!\n",
                              activeGpsRx, activeGpsTx, (unsigned long)activeGpsBaud);
                if (activeGpsRx == 17) {
                    Serial.println("  [NOTE] TX/RX wires are swapped (GPS TX is on GPIO 17).");
                }
                return;
            }
        }
    }

    activeGpsRx = 16;
    activeGpsTx = 17;
    activeGpsBaud = 9600;
    GPSSerial.end();
    GPSSerial.setRxBufferSize(1024);
    GPSSerial.begin(9600, SERIAL_8N1, 16, 17);
    Serial.println("  [FAIL] 0 NMEA sentences received.");
    Serial.println("         Check: 1) NEO-6M power LED ON (VCC -> 3V3/VIN, GND -> GND)");
    Serial.println("                2) GPS TX -> ESP32 GPIO 16, GPS RX -> ESP32 GPIO 17");
}

void setup() {
    Serial.begin(115200);
    delay(800);
    Serial.println("\n=======================================================");
    Serial.println("   BUOY_01 ISOLATED DIAGNOSTIC: ULTRASONIC + NEO-6M");
    Serial.println("=======================================================");

    detectUltrasonic();
    detectGps();

    Serial.println("\n--- LIVE STREAM (Type 'raw' for GPS NMEA text, 'scan' to re-probe) ---");
}

void loop() {
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();
        if (cmd.equalsIgnoreCase("raw")) {
            showRawNmea = !showRawNmea;
            Serial.printf("[CMD] Raw NMEA output: %s\n", showRawNmea ? "ON" : "OFF");
        } else if (cmd.equalsIgnoreCase("scan")) {
            detectUltrasonic();
            detectGps();
        }
    }

    while (GPSSerial.available()) {
        char c = (char)GPSSerial.read();
        totalGpsBytes++;
        if (showRawNmea) Serial.write(c);
        gps.encode(c);
    }

    static uint32_t lastPrintMs = 0;
    if (!showRawNmea && millis() - lastPrintMs >= 1500) {
        lastPrintMs = millis();

        float distCm = readActiveUltrasonicCm();
        bool hasFix = gps.location.isValid() && (gps.location.age() < 5000);
        uint32_t sats = gps.satellites.isValid() ? gps.satellites.value() : 0;

        if (distCm > 0) {
            Serial.printf("[US mode=%d] Dist = %5.1f cm  |  ", (int)activeUsMode, distCm);
        } else {
            Serial.print("[US] TIMEOUT (0 echo)   |  ");
        }

        Serial.printf("[GPS RX=%d@%lu] bytes=%lu | NMEA_OK=%lu | Err=%lu | Sats=%lu | Fix=%s",
                      activeGpsRx, (unsigned long)activeGpsBaud,
                      (unsigned long)totalGpsBytes,
                      (unsigned long)gps.passedChecksum(),
                      (unsigned long)gps.failedChecksum(),
                      (unsigned long)sats,
                      hasFix ? "YES" : "NO");

        if (hasFix) {
            Serial.printf(" -> Lat=%.6f, Lon=%.6f", gps.location.lat(), gps.location.lng());
        }
        Serial.println();
    }
}
