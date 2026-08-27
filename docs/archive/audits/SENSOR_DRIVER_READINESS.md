# SENSOR_DRIVER_READINESS — Phase B

**Date:** 2026-08-17 · **Author:** Independent Technical Auditor
**Scope:** implementation status, traceability, and (for missing drivers only) an implementation **plan**.
**Classification:** `[IMPLEMENTED]` / `[PARTIALLY IMPLEMENTED]` / `[MISSING]` per sensor, with file-level evidence.
> **STATUS UPDATE 2026-08-17 — G16/G17 IMPLEMENTED.** MS5837 and BME280 drivers now exist (`firmware/src/drivers/`), the Task B3 plan below has been **executed**, and the suite grew 20 → 27 tests. See `docs/SENSOR_IMPLEMENTATION_REPORT.md` for source files, tests, and limitations. Sections 1–2 below reflect the completed state.

---

## TASK B1 — Implementation status

| Sensor | Role in V1 | Driver | Status |
|---|---|---|---|
| **MS5837-30BA01** probe (I2C 0x76) | Primary stage (absolute pressure at riverbed) | `firmware/src/drivers/ms5837.{h,cpp}` — self-contained driver: reset, PROM CRC-4 gate, 30BA model gate, D1/D2 @ OSR8192, second-order compensated math | **[IMPLEMENTED][TESTED]** (gap G16 closed 2026-08-17) |
| **BME280** (I2C 0x77) | Barometric reference for stage math + cabin RH ingress alarm | `firmware/src/drivers/bme280.{h,cpp}` — chip-id gate (0x60), calibration decode (incl. nibble-packed dig_H4/H5), forced mode, int32/int64 compensation | **[IMPLEMENTED][TESTED]** (gap G17 closed 2026-08-17) |
| **GPS** (NEO-6M/ATGM336H-class, optional V1.1) | Geofence, recovery datum | `firmware/src/asset_protection/gps_interface.{h,cpp}` + `nmea_parser.{h,cpp}` + `geofence_manager/` | **[IMPLEMENTED]** — hardware optional; native-tested |
| **MPU6050** (I2C 0x68) | Tilt, motion-G, movement analyzer | `firmware/src/sensor_manager.cpp` (Adafruit MPU6050 lib @^2.2.6) | **[IMPLEMENTED]** |
| **JSN-SR04T-2.0** ultrasonic | Freeboard, overtopping/wave health | `firmware/src/sensor_manager.cpp` (10 µs trigger / echo / 30 ms timeout) | **[IMPLEMENTED]** |

**Global facts (verified 2026-08-17):**
- `firmware/platformio.ini` `lib_deps` = RadioLib, ArduinoJson, Adafruit MPU6050, Adafruit Unified Sensor. **No MS5837/BME280 library is declared.**
- `firmware/test/mocks/` = `Arduino.h`, `Preferences.h`, `RadioLib.h`, `Adafruit_MPU6050.h`. **No MS5837/BME280 mock exists.**
- `sensor_manager.cpp` explicitly initializes only the ultrasonic GPIO pair and the MPU6050; the native path surfaces `FAULT_SENSOR | FAULT_IMU` rather than fabricating data (G4 discipline). No `Wire.begin()` call anywhere **[MISSING — noted in `ENGINEERING_MATURITY_REPORT.md`]**: the S3 I2C driver needs an explicit `Wire.begin(SDA, SCL)` for the two new I2C parts.

---

## TASK B2 — Traceability table

| Sensor | Driver source | Native test | Mock | Integration point (firmware) | Doc reference | Build |
|---|---|---|---|---|---|---|
| MS5837 | **— (MISSING)** | **—** | **—** | `sensor_manager` (planned) → `telemetry_manager.collectAndSend` → packet `stage` | `V1_HARDWARE_ARCHITECTURE.md` §11.1; `BOM_FINAL.md` row 15; `NODE_STATE_MACHINE.md` (stage math) | not buildable (no lib) |
| BME280 | **— (MISSING)** | **—** | **—** | `sensor_manager` (planned) → telemetry `baroPa`/`rhPercent` + fault bit | `01_final_hardware_architecture.md`; `09_waterproofing.md` (RH alarm) | not buildable (no lib) |
| GPS | `asset_protection/gps_interface.cpp`, `nmea_parser.cpp` | `test_nmea_parser` (GGA/GLL/RMC, checksum, void fix), `test_geo_haversine_and_bearing` | Arduino.h `Serial1` | `telemetry_manager.cpp:54-62` (`_gps.begin()`, gated by hardware presence), `:437-441` fix recording | `HARDWARE_INTEGRATION_GUIDE.md` §4; `BOM_FINAL.md` §4 | **[VERIFIED]** ESP32 build PASS |
| MPU6050 | `sensor_manager.cpp` (`_mpu.begin(0x68)`, ranges, 21 Hz filter) | `test_movement_analyzer_states`; fault-flag tests | `Adafruit_MPU6050.h` mock | `telemetry_manager.collectAndSend` → tilt/motion-G → alarm + payload | `hardware/archive/README_V0.md` §2.2; `BOM_FINAL.md` row 17 | **[VERIFIED]** |
| JSN-SR04T | `sensor_manager.cpp` (trigger/echo, `FAULT_SENSOR` on timeout) | fault-flag tests (dead sensor → error, never "dry") | Arduino.h `pulseIn` | `telemetry_manager.collectAndSend` → `waterLevelMm` | `HARDWARE_INTEGRATION_GUIDE.md` §1.2; `BOM_FINAL.md` row 16 | **[VERIFIED]** |

**Testing state:** native suite **27/27 PASS** (2026-08-17) — includes 7 new G16/G17 tests (driver math/I2C sequence, CRC/chip-id gates, NACK path, datasheet vector, telemetry round-trip + bounds, manager stage math); ESP32-S3 build **SUCCESS** (RAM 7.5 %, Flash 13.8 %). Test double: `firmware/test/mocks/Wire.h` (scripted FIFO I2C).

---

## TASK B3 — Implementation plan (plan only — no code written)

Both missing drivers follow the same pattern already proven by MPU6050: library-backed driver in `sensor_manager`, mock-based native test, fault-bit integration, telemetry fields, then ESP32 build gate.

### MS5837-30BA01 (G16) — primary stage sensor

1. **Library:** `blueRobotics/MS5837` (or `adafruit/Adafruit MS5837`) added to `platformio.ini` `lib_deps` + a matching header mock under `firmware/test/mocks/`. Rationale: same Arduino-library style as the existing MPU6050 dependency; no new architecture.
2. **Interfaces required:** `begin()` (I2C 0x76, `Wire.begin(HAL::I2C_SDA, HAL::I2C_SCL)` first — currently absent); `read()` performing a conversion (OSR 256) + `pressure()`/`temperature()` getters; conversion to absolute stage via `stage_mm = (P_abs − P_atm) / (ρ(T)·g)` with `P_atm` from BME280 and field-zero offset stored in NVS (`config_manager` new key, e.g. `stage_zero`).
3. **FreeRTOS integration:** none — the shipped firmware is Arduino-superloop. Read in `SensorManager::readSensors()` inside the existing 5-min cycle; VEXT rail on for the probe during the sample (probe is on Vext per `03_pcb_block_diagram.md`).
4. **Telemetry integration:** new `stage_mm` field in `TelemetryData` + packet JSON; new fault bit `FAULT_PROBE` (or reuse the fault mask) set on conversion failure — same "error, never fabricated value" rule as G4. Alarm path: compare `stage_mm` against `waterAlarmThresholdMm` (this is the *primary* stage source for the buoy; ultrasonic becomes health-only).
5. **Testing strategy:** mock `MS5837` class in native tests — (a) valid conversion → stage math within tolerance for a known pressure delta; (b) failed conversion → fault bit set, packet not flagged as valid stage; (c) datum zero: given the field-zero offset, reported stage equals the reference staff reading; (d) I2C-address scan sanity (0x76). HIL: 10 m cable I2C integrity at 100 kHz with 2.2 kΩ pull-ups (G5) — **[UNKNOWN] until measured**.

### BME280 (G17) — barometric reference + cabin RH

1. **Library:** `adafruit/Adafruit BME280 Library` added to `lib_deps` + mock. (BMP280 rejected — no RH ingress warning, per `02_bill_of_materials.md` row 18.)
2. **Interfaces required:** `begin()` (I2C 0x77, SDO→3V3 strapping is a PCB requirement, not firmware); `readPressure()` (Pa), `readHumidity()` (%), `readTemperature()` (°C); a forced-mode or low-power sample pattern to keep the ~3 µA sample cost (always-on rail — sleep ≈ 0.1–1 µA **[INFERRED]**).
3. **FreeRTOS integration:** none (superloop). Sample once per wake cycle alongside the probe; leave in sleep mode between cycles.
4. **Telemetry integration:** new `baroPa` + `rhPercent` fields; RH trend alarm (sustained > 80 %, alarm at 85 %) feeding the existing fault/alarm path (`09_waterproofing.md` §3.3); BME280 pressure consumed by the stage math (above).
5. **Testing strategy:** mock in native tests — (a) absolute→gauge conversion: known probe/bme pressure delta reproduces expected water column; (b) RH threshold logic (trend + alarm states); (c) sensor failure → fault bit, stage math marked "baro unavailable" (valid only if the doc allows it — `NODE_STATE_MACHINE.md`: "barometer is present or marked unavailable").

### Shared prerequisites

- `Wire.begin(HAL::I2C_SDA, HAL::I2C_SCL)` in `SensorManager::begin()` (currently missing for the whole I2C bus).
- I2C address freeze (no conflicts): **0x68 MPU6050 · 0x76 MS5837 · 0x77 BME280** — already consistent across `03_pcb_block_diagram.md`, `PIN_MAPPING.md`, `BOM_FINAL.md`, `WIRING_DIAGRAMS.md` **[VERIFIED]**.
- After both drivers land: native suite re-run (expect 20 → ~24+ tests), ESP32 build, then `BOM_FINAL.md` P1-1 gating note removed and rows #15/#18 move to "purchasable".

**Gate:** **EXECUTED 2026-08-17** — the plan above is now implemented (`docs/SENSOR_IMPLEMENTATION_REPORT.md`); P1-1 is closed and the BOM purchase gate for rows #15/#18 is lifted (`docs/FINAL_PROCUREMENT_PACKAGE.md`).
