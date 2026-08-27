#ifndef DRIVERS_BME280_H
#define DRIVERS_BME280_H

#include <cstdint>

#if defined(TARGET_ESP32)
#include <Arduino.h>
#include <Wire.h>
#else
#include "mocks/Arduino.h"
#include "mocks/Wire.h"
#endif

// BME280 combined barometric pressure / humidity / temperature sensor
// (I2C address 0x77, SDO strapped to 3.3 V on the carrier PCB).
//
// Gap G17 implementation (docs/SENSOR_DRIVER_READINESS.md Task B3).
// Self-contained driver: no external library. Compensation formulas are
// transcriptions of the Bosch datasheet (BST-BME280-DS002) integer math:
//   - temperature: int32 variant
//   - pressure:    int64 variant (matches the datasheet worked example
//                  exactly: adc_T=519888, adc_P=415148 ->
//                  25.08 C, 100653.25 Pa, verified in Python before coding)
//   - humidity:    int32 variant
// Cross-checked against the Adafruit BME280 library (widely deployed
// transcription of the same Bosch formulas), including the nibble-packed
// dig_H4/dig_H5 decode with signed high-byte handling.
//
// Power: forced-mode measurements (write ctrl_meas, ~5 ms conversion at
// 1x oversampling), then back to sleep — suits the always-on rail budget
// (~0.1-1 uA sleep).
class BME280Driver {
public:
    static constexpr uint8_t I2C_ADDR = 0x77;
    static constexpr uint8_t CHIP_ID_EXPECTED = 0x60; // BME280 (BMP280: 0x58)
    static constexpr uint8_t REG_CHIPID = 0xD0;
    static constexpr uint8_t REG_CTRL_HUM = 0xF2;
    static constexpr uint8_t REG_CTRL_MEAS = 0xF4;
    static constexpr uint8_t REG_CONFIG = 0xF5;
    static constexpr uint8_t REG_PRESS_MSB = 0xF7; // 8-byte block 0xF7..0xFE
    // Forced mode, osrs_t=1, osrs_p=1 (20-bit temp + pressure).
    static constexpr uint8_t CTRL_MEAS_FORCED_1X = 0x25;

    BME280Driver() {}

    // Read chip id, calibration (0x88 block of 26 bytes + 0xE1 block of 7),
    // and configure forced mode. Returns false (fault) on any failure.
    // Consumes 34 I2C response bytes.
    bool begin();

    // Trigger a forced measurement, wait for conversion, read the 8-byte
    // data block and compensate. Returns false on I2C failure.
    bool read();

    float temperatureC() const { return _temperatureC; }
    float pressurePa() const { return _pressurePa; }   // absolute, Pa
    float humidityPct() const { return _humidityPct; } // relative, %
    bool lastReadOk() const { return _lastReadOk; }
    bool initialized() const { return _initialized; }

private:
    struct Calib {
        int32_t T1, T2, T3;
        int32_t P1, P2, P3, P4, P5, P6, P7, P8, P9;
        int32_t H1, H2, H3, H4, H5, H6;
    };
    bool readBytes(uint8_t reg, uint8_t* out, uint8_t n);
    bool writeReg(uint8_t reg, uint8_t val);
    void compensate(uint32_t adcT, uint32_t adcP, uint16_t adcH);

    Calib _cal = {0};
    bool _initialized = false;
    bool _lastReadOk = false;
    int32_t _tFine = 0;
    float _temperatureC = 0.0f;
    float _pressurePa = 0.0f;
    float _humidityPct = 0.0f;
};

#endif // DRIVERS_BME280_H
