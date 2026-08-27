#ifndef DRIVERS_MS5837_H
#define DRIVERS_MS5837_H

#include <cstdint>

#if defined(TARGET_ESP32)
#include <Arduino.h>
#include <Wire.h>
#else
#include "mocks/Arduino.h"
#include "mocks/Wire.h"
#endif

// MS5837-30BA submersible pressure/temperature sensor (I2C address 0x76).
//
// Gap G16 implementation (docs/SENSOR_DRIVER_READINESS.md Task B3).
// Self-contained driver: no external library. The compensation math is a
// transcription of the datasheet simplified model with full second-order
// temperature compensation, cross-checked against the reference
// BlueRobotics MS5837 library (github.com/bluerobotics/BlueRobotics_MS5837_Library,
// MS5837.cpp) and verified with an independent Python implementation
// (docs/SENSOR_IMPLEMENTATION_REPORT.md).
//
// Deviations from the reference, deliberately:
//  - begin() FAILS if the PROM CRC-4 check fails, or if the part is not a
//    genuine MS5837-30BA (C[1] sensitivity word outside [26000, 37000]).
//    The BOM (BOM_FINAL.md row 15) fits only the 30BA probe, so any other
//    part is a wiring/part fault and must surface as FAULT_PROBE.
//  - The 02BA math branch is omitted (not a fitted part).
//
// Conversion uses OSR 8192 (commands 0x4A / 0x5A, ~20 ms max each), the
// highest-resolution setting, matching the reference library. At the node's
// 5-minute cadence the ~40 ms per sample is negligible.
class MS5837Driver {
public:
    static constexpr uint8_t I2C_ADDR = 0x76;
    static constexpr uint8_t CMD_RESET = 0x1E;
    static constexpr uint8_t CMD_ADC_READ = 0x00;
    static constexpr uint8_t CMD_CONVERT_D1_OSR8192 = 0x4A;
    static constexpr uint8_t CMD_CONVERT_D2_OSR8192 = 0x5A;
    static constexpr uint16_t PROM_READ_BASE = 0xA0;

    // Sensitivity (PROM word 1) bounds for a genuine MS5837-30BA, per the
    // BlueRobotics model-detection thresholds.
    static constexpr uint16_t SENS_30BA_MIN = 26000;
    static constexpr uint16_t SENS_30BA_MAX = 37000;

    MS5837Driver() {}

    // Reset, read the 8 PROM words, verify CRC-4 and validate the 30BA model.
    // Returns false (fault) on any failure. Consumes 16 I2C response bytes
    // on the Wire bus (8 x 2-byte PROM words).
    bool begin();

    // One D1+D2 conversion pair at OSR 8192. Blocking for ~40 ms total
    // (datasheet max conversion time), which is negligible inside the node's
    // 5-minute wake cycle. Returns false on I2C failure.
    bool read();

    // Absolute pressure in mbar (1 mbar = 100 Pa).
    float pressureMbar() const { return _pressureMbar; }
    // Probe temperature in degrees Celsius (used for water-density staging).
    float temperatureC() const { return _temperatureC; }
    bool lastReadOk() const { return _lastReadOk; }
    bool initialized() const { return _initialized; }

private:
    bool readBytes(uint8_t reg, uint8_t* out, uint8_t n);
    bool writeCmd(uint8_t cmd);
    static uint8_t crc4(const uint16_t prom[8]);
    void calculate(uint32_t d1, uint32_t d2);

    uint16_t _prom[8] = {0};
    bool _initialized = false;
    bool _lastReadOk = false;
    float _pressureMbar = 0.0f;
    float _temperatureC = 0.0f;
};

#endif // DRIVERS_MS5837_H
