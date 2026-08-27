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

#include "drivers/ms5837.h"
#include "drivers/bme280.h"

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

    // Fault bits set this cycle (FAULT_* from packet_manager.h)
    uint8_t _faultFlags = 0;

    // Cached values
    uint32_t _waterLevelMm = 0;
    float _temperature = 0.0f;
    float _tiltAngleDeg = 0.0f;
    float _motionG = 0.0f; // |accel|/9.81 - 1 (0 = static), for movement analyzer

    // G16/G17: submersible pressure probe + barometric reference
    MS5837Driver _ms5837;
    BME280Driver _bme280;
    bool _ms5837Initialized = false;
    bool _bme280Initialized = false;
    float _pressureMbar = 0.0f; // probe absolute pressure (last good read)
    float _probeTempC = 0.0f;
    float _baroPa = 0.0f;       // atmospheric pressure (last good read)
    float _humidityPct = 0.0f;
    float _airTempC = 0.0f;
    uint32_t _stageMm = 0;      // stage above install datum
    uint32_t _stageDatumMm = 0; // field-zero offset (install-time calibration)
    bool _stageValid = false;

    // stage = (P_abs - P_atm) / (rho * g), freshwater rho = 1000 kg/m^3.
    // P_atm = BME280 when present, else standard atmosphere (baro unavailable).
    void updateStage();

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

    // --- G16/G17 accessors ---
    uint32_t getStageMm() const { return _stageMm; }
    bool isStageValid() const { return _stageValid; }
    float getBaroPa() const { return _baroPa; }
    float getHumidityPct() const { return _humidityPct; }
    float getAirTempC() const { return _airTempC; }
    bool isProbePresent() const { return _ms5837Initialized; }
    bool isBaroPresent() const { return _bme280Initialized; }
    // Install-time field zero: stage is reported relative to this datum.
    void setStageDatumMm(uint32_t datumMm) { _stageDatumMm = datumMm; }

    // Physical configurations
    void setSensorHeightMm(uint32_t heightMm) { _sensorHeightMm = heightMm; }
};

#endif // SENSOR_MANAGER_H
