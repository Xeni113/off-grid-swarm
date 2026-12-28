#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <TinyGPSPlus.h>

// Pin candidates matching your project wiring
constexpr int PIN_SDA = 21;
constexpr int PIN_SCL = 22;

constexpr int US_A_TRIG = 32, US_A_ECHO = 33; // Project config.h pins
constexpr int US_B_TRIG = 4, US_B_ECHO = 2;   // Alternate GST pins

constexpr int GPS_PIN_1 = 16; // Default ESP32 RX <- GPS TX
constexpr int GPS_PIN_2 = 17; // Default ESP32 TX -> GPS RX

Adafruit_MPU6050 mpu;
TinyGPSPlus gps;
HardwareSerial GPSPort(1);

uint8_t detectedMpuAddr = 0;
int activeTrig = -1, activeEcho = -1;
int activeGpsRx = GPS_PIN_1, activeGpsTx = GPS_PIN_2;
uint32_t activeGpsBaud = 9600;
uint32_t rawGpsBytes = 0;
uint32_t nmeaSentences = 0;

float pingUltrasonicCm(int trig, int echo)
{
    pinMode(trig, OUTPUT);
    pinMode(echo, INPUT);
    digitalWrite(trig, LOW);
    delayMicroseconds(4);
    digitalWrite(trig, HIGH);
    delayMicroseconds(10);
    digitalWrite(trig, LOW);

    unsigned long us = pulseIn(echo, HIGH, 30000UL);
    if (us == 0)
        return -1.0f;
    return (us * 0.0343f) / 2.0f;
}

void detectUltrasonicPins()
{
    Serial.println("\n[TEST 1/3] Probing JSN-SR04T Ultrasonic on (32,33) and (4,2)...");
    for (int attempt = 0; attempt < 4; attempt++)
    {
        float dA = pingUltrasonicCm(US_A_TRIG, US_A_ECHO);
        if (dA > 0)
        {
            activeTrig = US_A_TRIG;
            activeEcho = US_A_ECHO;
            Serial.printf("  [PASS] Ultrasonic active on TRIG=32, ECHO=33 (%.1f cm)\n", dA);
            return;
        }
        delay(60);
        float dB = pingUltrasonicCm(US_B_TRIG, US_B_ECHO);
        if (dB > 0)
        {
            activeTrig = US_B_TRIG;
            activeEcho = US_B_ECHO;
            Serial.printf("  [PASS] Ultrasonic active on TRIG=4, ECHO=2 (%.1f cm)\n", dB);
            return;
        }
        delay(60);
    }
    Serial.println("  [FAIL] No echo on (32,33) or (4,2). Check: 5V VIN power, GND, ECHO 3.3V divider, and target > 25 cm.");
}

void detectMpu6050()
{
    Serial.println("\n[TEST 2/3] Scanning I2C (SDA=21, SCL=22) for MPU6050 (0x68 & 0x69)...");
    Wire.begin(PIN_SDA, PIN_SCL);
    Wire.setClock(100000);

    for (uint8_t addr : {0x68, 0x69})
    {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0 && mpu.begin(addr, &Wire))
        {
            detectedMpuAddr = addr;
            mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
            mpu.setGyroRange(MPU6050_RANGE_500_DEG);
            mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
            Serial.printf("  [PASS] MPU6050 initialized at I2C address 0x%02X!\n", addr);
            return;
        }
    }
    Serial.println("  [FAIL] MPU6050 not responding at 0x68 or 0x69. Check 3.3V, GND, SDA=21, SCL=22.");
}

bool probeGpsConfig(int rxPin, int txPin, uint32_t baud)
{
    GPSPort.end();
    GPSPort.begin(baud, SERIAL_8N1, rxPin, txPin);
    uint32_t t0 = millis();
    int validChars = 0;
    bool sawDollar = false;

    while (millis() - t0 < 1500)
    {
        while (GPSPort.available())
        {
            char c = (char)GPSPort.read();
            if (c == '$')
                sawDollar = true;
            if ((c >= 32 && c <= 126) || c == '\r' || c == '\n')
                validChars++;
            if (gps.encode(c))
                nmeaSentences++;
        }
    }
    rawGpsBytes += validChars;
    return (sawDollar && validChars > 10);
}

void detectGps()
{
    Serial.println("\n[TEST 3/3] Auto-probing NEO-6M GPS UART pins & baud rate...");
    const int pinPairs[2][2] = {{16, 17}, {17, 16}};
    const uint32_t bauds[2] = {9600, 38400};

    for (auto &pair : pinPairs)
    {
        for (uint32_t b : bauds)
        {
            if (probeGpsConfig(pair[0], pair[1], b))
            {
                activeGpsRx = pair[0];
                activeGpsTx = pair[1];
                activeGpsBaud = b;
                Serial.printf("  [PASS] NMEA stream found on ESP32 RX=%d, TX=%d @ %lu baud!\n",
                              activeGpsRx, activeGpsTx, (unsigned long)activeGpsBaud);
                return;
            }
        }
    }
    // Leave default 16/17 @ 9600 open in case module boots slowly
    GPSPort.end();
    GPSPort.begin(9600, SERIAL_8N1, 16, 17);
    Serial.println("  [FAIL] No NMEA sentences detected. Check GPS VCC (3.3V/5V), GND, and TX->GPIO16.");
}

void setup()
{
    Serial.begin(115200);
    delay(800);
    Serial.println("\n=======================================================");
    Serial.println("  BUOY_01 COMPONENT DIAGNOSTIC & AUTO-CONFIGURATOR");
    Serial.println("=======================================================");

    detectUltrasonicPins();
    detectMpu6050();
    detectGps();

    Serial.println("\n--- LIVE STREAM (Updating every 1.5s | Ctrl+C to exit) ---");
}

void loop()
{
    while (GPSPort.available())
    {
        char c = (char)GPSPort.read();
        rawGpsBytes++;
        if (gps.encode(c))
            nmeaSentences++;
    }

    static uint32_t lastPrint = 0;
    if (millis() - lastPrint >= 1500)
    {
        lastPrint = millis();

        // 1. Ultrasonic reading
        float dist = (activeTrig != -1)
                         ? pingUltrasonicCm(activeTrig, activeEcho)
                         : max(pingUltrasonicCm(32, 33), pingUltrasonicCm(4, 2));

        // 2. MPU6050 reading
        float tilt = NAN, accelNorm = NAN;
        if (detectedMpuAddr != 0)
        {
            sensors_event_t a, g, t;
            if (mpu.getEvent(&a, &g, &t))
            {
                accelNorm = sqrtf(sq(a.acceleration.x) + sq(a.acceleration.y) + sq(a.acceleration.z));
                if (accelNorm > 0.1f)
                {
                    tilt = acosf(constrain(a.acceleration.z / accelNorm, -1.0f, 1.0f)) * 180.0f / PI;
                }
            }
        }

        // 3. Print combined status line
        Serial.printf("[US pin=%d/%d] ", activeTrig, activeEcho);
        if (dist > 0)
            Serial.printf("Dist=%.1fcm | ", dist);
        else
            Serial.print("Dist=TIMEOUT | ");

        if (detectedMpuAddr != 0 && isfinite(tilt))
        {
            Serial.printf("[MPU 0x%02X] Tilt=%.1fdeg (|a|=%.2f) | ", detectedMpuAddr, tilt, accelNorm);
        }
        else
        {
            Serial.print("[MPU] ERR | ");
        }

        Serial.printf("[GPS RX=%d@%lu] bytes=%lu nmea=%lu sats=%lu fix=%s",
                      activeGpsRx, (unsigned long)activeGpsBaud,
                      (unsigned long)rawGpsBytes, (unsigned long)nmeaSentences,
                      gps.satellites.isValid() ? gps.satellites.value() : 0UL,
                      (gps.location.isValid() && gps.location.age() < 5000) ? "YES" : "NO");

        if (gps.location.isValid())
        {
            Serial.printf(" (%.6f, %.6f)", gps.location.lat(), gps.location.lng());
        }
        Serial.println();
    }
}