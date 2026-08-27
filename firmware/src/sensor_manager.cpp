#include "sensor_manager.h"
#include "packet_manager.h" // FAULT_SENSOR / FAULT_IMU
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

SensorManager::SensorManager() {}

bool SensorManager::begin(bool simulationMode) {
    (void)simulationMode; // Simulation is deliberately unsupported in field firmware.

#if defined(TARGET_ESP32)
    // Setup ultrasonic trigger and echo pins
    pinMode(HAL::ULTRASONIC_TRIG, OUTPUT);
    pinMode(HAL::ULTRASONIC_ECHO, INPUT);
    digitalWrite(HAL::ULTRASONIC_TRIG, LOW);
    
    // Explicit I2C bus init on the HAL pins (SDA 21 / SCL 22) — the bus must
    // be started before any I2C sensor (MPU6050, MS5837, BME280) is used.
    Wire.begin(HAL::I2C_SDA, HAL::I2C_SCL);

    // Try to connect to MPU6050
    if (_mpu.begin(0x68)) {
        _mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
        _mpu.setGyroRange(MPU6050_RANGE_250_DEG);
        _mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
        _mpuInitialized = true;
        Serial.println("[SensorManager] MPU6050 IMU initialized successfully.");
    } else {
        Serial.println("[SensorManager] WARNING: MPU6050 IMU not found at 0x68.");
        _mpuInitialized = false;
    }
#else
    _mpuInitialized = true; // native: physical IMU absent, surfaced as FAULT_IMU below
#endif

    // G16/G17: submersible pressure probe (0x76) + barometric reference (0x77).
    // begin() verifies identity (PROM CRC-4 + 30BA model / chip id + calibration)
    // and fails cleanly when the part is missing — fault flags, never fabricated
    // data (G4 discipline).
    _ms5837Initialized = _ms5837.begin();
    _bme280Initialized = _bme280.begin();
    if (_ms5837Initialized) {
        Serial.println("[SensorManager] MS5837-30BA probe initialized (I2C 0x76).");
    } else {
        Serial.println("[SensorManager] WARNING: MS5837 probe not found / rejected at 0x76.");
    }
    if (_bme280Initialized) {
        Serial.println("[SensorManager] BME280 initialized (I2C 0x77).");
    } else {
        Serial.println("[SensorManager] WARNING: BME280 not found / rejected at 0x77.");
    }

    _faultFlags = _mpuInitialized ? 0 : FAULT_IMU;
    if (!_ms5837Initialized) _faultFlags |= FAULT_PROBE;
    if (!_bme280Initialized) _faultFlags |= FAULT_BARO;
    _state = (_mpuInitialized || _ms5837Initialized || _bme280Initialized)
                 ? SensorState::READY
                 : SensorState::SENSOR_ERROR;
    return _mpuInitialized || _ms5837Initialized || _bme280Initialized;
}

float SensorManager::calculateTilt(float ax, float ay, float az) {
    float totalAcceleration = sqrt(ax * ax + ay * ay + az * az);
    if (totalAcceleration < 0.001f) return 0.0f;
    
    float ratio = az / totalAcceleration;
    // Clamp to prevent NaN issues with acos due to rounding errors
    if (ratio > 1.0f) ratio = 1.0f;
    if (ratio < -1.0f) ratio = -1.0f;
    
    // Calculate angle with the vertical axis (Z-axis) in degrees
    float angleRad = acos(ratio);
    return angleRad * (180.0f / M_PI);
}

bool SensorManager::readSensors() {
    bool success = true;
    _faultFlags = 0;

#if defined(TARGET_ESP32)
    // 1. Read JSN-SR04T Ultrasonic Sensor
    // Emit 10us Trigger Pulse
    digitalWrite(HAL::ULTRASONIC_TRIG, LOW);
    delayMicroseconds(2);
    digitalWrite(HAL::ULTRASONIC_TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(HAL::ULTRASONIC_TRIG, LOW);

    // Read Pulse duration from Echo Pin (timeout after 30ms -> ~5 meters range)
    unsigned long durationUs = pulseIn(HAL::ULTRASONIC_ECHO, HIGH, 30000);
    
    if (durationUs > 0) {
        // Distance = (Duration * speed of sound (343m/s)) / 2
        // speed = 0.0343 cm/us = 0.343 mm/us
        float distanceMm = ((float)durationUs * 0.343f) / 2.0f;
        
        if (distanceMm < _sensorHeightMm) {
            _waterLevelMm = _sensorHeightMm - (uint32_t)distanceMm;
        } else {
            _waterLevelMm = 0; // Sensor read succeeded, but water is below riverbed reference
        }
    } else {
        // Failed ultrasonic reading (no pulse back): distinguish from "no flood".
        _waterLevelMm = 0;
        _faultFlags |= FAULT_SENSOR;
        success = false;
    }

    // 2. Read MPU6050 IMU Accelerometer/Temperature
    if (_mpuInitialized) {
        sensors_event_t accel, gyro, temp;
        if (_mpu.getEvent(&accel, &gyro, &temp)) {
            _temperature = temp.temperature;
            _tiltAngleDeg = calculateTilt(accel.acceleration.x, accel.acceleration.y, accel.acceleration.z);
            const float mag = sqrt(accel.acceleration.x * accel.acceleration.x +
                                   accel.acceleration.y * accel.acceleration.y +
                                   accel.acceleration.z * accel.acceleration.z);
            _motionG = (mag > 0.01f) ? (mag / 9.81f - 1.0f) : 0.0f;
        } else {
            _faultFlags |= FAULT_IMU;
            _motionG = 0.0f;
            success = false;
        }
    } else {
        _temperature = -999.0f;
        _tiltAngleDeg = 0.0f;
        _motionG = 0.0f;
        _faultFlags |= FAULT_IMU;
        success = false;
    }
#else
    // Native builds have no physical ultrasonic/IMU. Surface this explicitly
    // (G4: an error is reported, never fabricated "dry" data).
    _faultFlags |= FAULT_SENSOR;
    _faultFlags |= FAULT_IMU;
    success = false;
#endif

    // G16/G17: probe + baro run the real driver code on every build. On the
    // ESP32 they read physical silicon; on native they exercise the identical
    // I2C/compensation path against the Wire mock (fault-flagged if unseeded).
    if (_ms5837Initialized) {
        if (_ms5837.read()) {
            _pressureMbar = _ms5837.pressureMbar();
            _probeTempC = _ms5837.temperatureC();
        } else {
            _faultFlags |= FAULT_PROBE;
            success = false;
        }
    } else {
        _faultFlags |= FAULT_PROBE;
    }

    if (_bme280Initialized) {
        if (_bme280.read()) {
            _baroPa = _bme280.pressurePa();
            _humidityPct = _bme280.humidityPct();
            _airTempC = _bme280.temperatureC();
        } else {
            _faultFlags |= FAULT_BARO;
            success = false;
        }
    } else {
        _faultFlags |= FAULT_BARO;
    }

    updateStage();

    _state = success ? SensorState::READY : SensorState::SENSOR_ERROR;
    return success;
}

void SensorManager::updateStage() {
    if (!_ms5837Initialized || _pressureMbar <= 0.0f) {
        _stageMm = 0;
        _stageValid = false;
        return;
    }
    // P_atm from the BME280 when present; otherwise standard atmosphere
    // (NODE_STATE_MACHINE.md: "barometer present or marked unavailable").
    float pAtmPa = (_bme280Initialized && _baroPa > 30000.0f) ? _baroPa : 101325.0f;
    float pAbsPa = _pressureMbar * 100.0f;
    float depthM = (pAbsPa - pAtmPa) / (1000.0f * 9.80665f); // rho = 1000 kg/m^3
    if (depthM < 0.0f) depthM = 0.0f;
    _stageMm = (uint32_t)(depthM * 1000.0f) + _stageDatumMm;
    _stageValid = true;
}
