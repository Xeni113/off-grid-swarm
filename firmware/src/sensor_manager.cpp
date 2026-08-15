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
    
    // Initialize I2C for MPU6050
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
    _mpuInitialized = true;
#endif

    _state = _mpuInitialized ? SensorState::READY : SensorState::SENSOR_ERROR;
    _faultFlags = _mpuInitialized ? 0 : FAULT_IMU;
    return _mpuInitialized;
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
    // Native builds have no physical sensors. Surface this explicitly.
    _faultFlags |= FAULT_SENSOR;
    _faultFlags |= FAULT_IMU;
    success = false;
#endif

    _state = success ? SensorState::READY : SensorState::SENSOR_ERROR;
    return success;
}
