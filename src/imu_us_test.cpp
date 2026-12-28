$utf8 = [System.Text.UTF8Encoding]::new($false)

$pio = [System.IO.File]::ReadAllText("platformio.ini")
if ($pio -notmatch "\[env:imu_us_test\]") {
    $envBlock = "`r`n[env:imu_us_test]`r`nextends = env`r`nbuild_src_filter = +<imu_us_test.cpp> -<main.cpp>`r`n"
    [System.IO.File]::WriteAllText("platformio.ini", $pio + $envBlock, $utf8)
}

[System.IO.File]::WriteAllText("src\imu_us_test.cpp", @'
#include <Arduino.h>
#include <Wire.h>

uint8_t imuAddr = 0;

bool initUniversalImu() {
    Wire.begin(21, 22);
    Wire.setClock(100000);
    for (uint8_t addr : {0x68, 0x69})
    {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0)
        {
            // Wake sensor (PWR_MGMT_1 = 0x6B -> 0x00) - works on MPU6050, MPU6500, MPU9250
            Wire.beginTransmission(addr);
            Wire.write(0x6B);
            Wire.write(0x00);
            if (Wire.endTransmission() == 0)
            {
                imuAddr = addr;
                return true;
            }
        }
    }
    return false;
}

bool readImuTilt(float &tiltDeg, float &accelG) {
    if (imuAddr == 0)
        return false;
    Wire.beginTransmission(imuAddr);
    Wire.write(0x3B); // ACCEL_XOUT_H
    if (Wire.endTransmission(false) != 0)
        return false;
    if (Wire.requestFrom((int)imuAddr, 6) != 6)
        return false;

    int16_t ax = (Wire.read() << 8) | Wire.read();
    int16_t ay = (Wire.read() << 8) | Wire.read();
    int16_t az = (Wire.read() << 8) | Wire.read();

    float gx = ax / 16384.0f;
    float gy = ay / 16384.0f;
    float gz = az / 16384.0f;
    accelG = sqrtf(gx * gx + gy * gy + gz * gz);
    if (accelG < 0.1f)
        return false;

    tiltDeg = acosf(constrain(gz / accelG, -1.0f, 1.0f)) * 180.0f / PI;
    return true;
}

float pingOnceCm(int trig, int echo) {
    pinMode(trig, OUTPUT);
    pinMode(echo, INPUT);
    digitalWrite(trig, LOW);
    delayMicroseconds(4);
    digitalWrite(trig, HIGH);
    delayMicroseconds(10);
    digitalWrite(trig, LOW);
    unsigned long us = pulseIn(echo, HIGH, 30000UL);
    return (us == 0) ? -1.0f : (us * 0.0343f) / 2.0f;
}

float pingMedian5Cm(int trig, int echo) {
    float valid[5];
    int count = 0;
    for (int i = 0; i < 5; i++)
    {
        float d = pingOnceCm(trig, echo);
        if (d > 20.0f && d < 450.0f)
            valid[count++] = d;
        delay(35); // Prevent ultrasonic echo overlap
    }
    if (count == 0)
        return -1.0f;
    for (int i = 0; i < count - 1; i++)
    {
        for (int j = i + 1; j < count; j++)
        {
            if (valid[j] < valid[i])
            {
                float t = valid[i];
                valid[i] = valid[j];
                valid[j] = t;
            }
        }
    }
    return valid[count / 2];
}

void setup() {
    Serial.begin(115200);
    delay(800);
    Serial.println("\n=== IMU + ULTRASONIC DIAGNOSTIC ===");
    if (initUniversalImu())
    {
        Serial.printf("[PASS] IMU awake at I2C 0x%02X (Universal MPU6050/6500/9250 mode)\n", imuAddr);
    }
    else
    {
        Serial.println("[FAIL] No IMU at 0x68 or 0x69 (Check 3V3, GND, SDA=21, SCL=22)");
    }
    Serial.println("Aim JSN-SR04T at a wall >30cm away (powered from 5V VIN)...\n");
}

void loop() {
    float tilt = 0, g = 0;
    bool imuOk = readImuTilt(tilt, g);
    float d32 = pingMedian5Cm(32, 33);
    float d4 = (d32 > 0) ? -1.0f : pingMedian5Cm(4, 2);

    if (imuOk)
        Serial.printf("[IMU 0x%02X] Tilt: %5.1f deg (|g|=%.2f)  |  ", imuAddr, tilt, g);
    else
        Serial.print("[IMU] ERR                             |  ");

    if (d32 > 0)
        Serial.printf("[US 32/33] %.1f cm\n", d32);
    else if (d4 > 0)
        Serial.printf("[US 4/2]   %.1f cm\n", d4);
    else
        Serial.println("[US] TIMEOUT (Check 5V VIN & target >25cm)");

    delay(800);
}
'@, $utf8)
