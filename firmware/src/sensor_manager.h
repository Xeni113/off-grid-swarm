#ifndef SENSOR_MANAGER_H
#define SENSOR_MANAGER_H

#include "hal_interface.h"

#if defined(TARGET_ESP32)
#include <Arduino.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#else
#include "mocks/Arduino.h"
#include "mocks/Adafruit_MPU6050.h"
#endif

enum class SensorState : uint8_t {
    READY,
    SENSOR_ERROR
};

class SensorManager {
private:
    Adafruit_MPU6050 _mpu;
    bool _mpuInitialized = false;
    SensorState _state = SensorState::SENSOR_ERROR;
    uint32_t _sensorHeightMm = 3000; // Physical installation height from riverbed (e.g. 3m)

    // Fault bits set this cycle (FAULT_SENSOR / FAULT_IMU from packet_manager.h)
    uint8_t _faultFlags = 0;

    // Cached values
    uint32_t _waterLevelMm = 0;
    float _temperature = 0.0f;
    float _tiltAngleDeg = 0.0f;
    float _motionG = 0.0f; // |accel|/9.81 - 1 (0 = static), for movement analyzer

    // Helper functions
    float calculateTilt(float ax, float ay, float az);

public:
    SensorManager();

    // Initialize sensors (MPU6050 I2C, JSN-SR04T Pins)
    bool begin(bool simulationMode = false);

    // Read and refresh sensor values
    bool readSensors();

    // Get cached data
    uint32_t getWaterLevelMm() const { return _waterLevelMm; }
    float getTemperature() const { return _temperature; }
    float getTiltAngleDeg() const { return _tiltAngleDeg; }
    SensorState getState() const { return _state; }
    bool hasError() const { return _state == SensorState::SENSOR_ERROR; }

    // Bitmask of FAULT_SENSOR / FAULT_IMU for this cycle (0 = both healthy)
    uint8_t getFaultFlags() const { return _faultFlags; }

    // |accel|/9.81 - 1 from the last IMU sample (feeds the movement analyzer)
    float getMotionMagnitudeG() const { return _motionG; }

    // Physical configurations
    void setSensorHeightMm(uint32_t heightMm) { _sensorHeightMm = heightMm; }
};

#endif // SENSOR_MANAGER_H
