# SENSOR_IMPLEMENTATION_REPORT — Phase 2 (G16 / G17)

**Date:** 2026-08-17 · **Author:** Principal Systems Engineer (completion mission)
**Scope:** implementation of the two missing drivers — **MS5837-30BA probe (G16)** and **BME280 (G17)** — per `docs/SENSOR_DRIVER_READINESS.md` Task B3. All work is repository-verifiable: code, unit tests, and both build gates re-run after the change.

---

## 1. What was implemented

| Gap | Sensor | Files | Status |
|---|---|---|---|
| G16 | MS5837-30BA submersible pressure probe (I2C 0x76) | `firmware/src/drivers/ms5837.h` + `.cpp` | **[IMPLEMENTED][TESTED]** |
| G17 | BME280 baro/RH/temp (I2C 0x77) | `firmware/src/drivers/bme280.h` + `.cpp` | **[IMPLEMENTED][TESTED]** |
| — | I2C bus init on the HAL pins | `firmware/src/sensor_manager.cpp` (`Wire.begin(SDA, SCL)` in `begin()`) | **[IMPLEMENTED]** — previously missing for the whole bus |
| — | Fault bits | `packet_manager.h` — `FAULT_PROBE = 0x40`, `FAULT_BARO = 0x80` | **[IMPLEMENTED]** |
| — | Telemetry fields | `packet_manager.{h,cpp}` — `stage` (mm), `baro` (Pa), `rh` (%) in `TelemetryData` + JSON (`stage`/`baro`/`rh`) + plausibility bounds | **[IMPLEMENTED][TESTED]** |
| — | Manager integration | `sensor_manager.{h,cpp}` — probe/baro read path, stage math with install datum, fault propagation; `telemetry_manager.cpp` — fields populated in `collectAndSend` | **[IMPLEMENTED]** |
| — | Test double | `firmware/test/mocks/Wire.h` — scripted FIFO I2C mock with write log | **[IMPLEMENTED]** |

**Design decision (deviation from the earlier plan in `SENSOR_DRIVER_READINESS.md` B3):** the drivers are **self-contained** (no Adafruit/BlueRobotics library dependency) rather than library-backed. Rationale: (a) the MS5837 Arduino libraries have API-version churn (`init()` vs `begin()`) and are not in the repo's dependency set; (b) in-tree drivers give a fully mock-able, testable I2C/compensation path with no external code; (c) `platformio.ini` stays unchanged. The compensation math is a **transcription of the same formulas the libraries implement** (Bosch datasheet for BME280; BlueRobotics reference for MS5837 — source fetched and cited below).

## 2. Math provenance (nothing invented)

| Driver | Formula source | Verification |
|---|---|---|
| MS5837 | Simplified model + second-order temperature compensation, transcribed from the reference `BlueRobotics_MS5837_Library/src/MS5837.cpp` (fetched 2026-08-17); PROM CRC-4 per the datasheet algorithm | Independent Python transcription produced identical results (P = 1001.8 mbar, T = 24.99 °C for the chosen PROM/D1/D2 vector); the C++ unit test asserts those hard-coded values |
| BME280 | Bosch datasheet (BST-BME280-DS002) integer math — temperature int32, pressure int64, humidity int32; dig_H4/H5 nibble decode with signed high byte per the Adafruit BME280 library (fetched 2026-08-17) | **Datasheet worked example reproduced exactly in Python before coding: adc_T=519888, adc_P=415148 → 25.08 °C, 100653.25 Pa.** The C++ test asserts the same vector |

The BME280 temperature/pressure vector is the **Bosch datasheet worked example** (raw values 519888/415148 and the dig_* constants are confirmed by multiple independent sources). The humidity vector (82.2861 % with adc_H=39656) is a **formula-consistency vector** — the same formulas as the Adafruit/Bosch int32 implementation — since the datasheet's humidity example values could not be located verbatim; it is documented as such in the test, not claimed as a datasheet dump.

## 3. Driver behavior

**MS5837Driver (`begin`):** reset → read 8 PROM words → **CRC-4 gate** (corrupt/bad PROM fails) → **model gate** (sensitivity word C[1] must be in [26000, 37000] = genuine 30BA; a 02BA part, MS5637, or empty bus fails). `read()`: D1 + D2 conversions at OSR 8192 (commands 0x4A/0x5A, ~20 ms each, negligible at the 5-min cadence). Output: absolute pressure (mbar) + probe temperature (°C).

**BME280Driver (`begin`):** chip-id gate (0x60; a BMP280 at 0x58 fails) → 26-byte calibration block (0x88–0xA1, dig_H1 at 0xA1) + 7-byte humidity block (0xE1–0xE7, nibble-packed dig_H4/H5) → configure forced mode (osrs 1×). `read()`: re-trigger forced measurement (~5 ms), read the 8-byte data block (0xF7–0xFE, MSB-first), compensate. Output: temperature (°C), absolute pressure (Pa), relative humidity (%).

**SensorManager:** both drivers run the identical code path on ESP32 and native (native exercises them against the Wire mock; ultrasonic/IMU remain fault-flagged on native per the existing G4 discipline). Fault propagation: missing/rejected part or failed read sets `FAULT_PROBE` / `FAULT_BARO` — never fabricated data. Stage math: `stage = (P_abs − P_atm)/(ρ·g)` with ρ = 1000 kg/m³ (freshwater) and `P_atm` from the BME280, falling back to standard atmosphere 1013.25 hPa when the barometer is unavailable (`NODE_STATE_MACHINE.md` semantics); install datum (`setStageDatumMm`) adds the field-zero offset.

## 4. FreeRTOS / blocking assessment

The shipped firmware is an Arduino superloop (no FreeRTOS in the build — `platformio.ini` `framework = arduino`). The drivers are **single-instance, non-reentrant, with bounded blocking** (~40 ms probe + ~5 ms baro per wake cycle, vs a 300 s cadence). They are structured as standalone classes with no global state beyond the shared `Wire` bus, so a future ESP-IDF/FreeRTOS port can call them from a single sensor task without modification. No task, semaphore, or ISR usage is required.

## 5. Tests and coverage

Native suite grew **20 → 27 tests, all PASS** (re-run 2026-08-17). New tests in `firmware/test/test_native.cpp`:

| Test | Covers |
|---|---|
| `test_ms5837_driver_math_and_i2c` | begin (reset cmd, PROM read, CRC + model gates), conversion commands 0x4A/0x5A, math vector → 1001.8 mbar / 24.99 °C |
| `test_ms5837_crc_rejects_bad_prom` | CRC-4 gate: corrupt word 0 → begin fails |
| `test_ms5837_read_fails_when_bus_silent` | I2C NACK path: empty bus → read fails, no fabricated value |
| `test_bme280_driver_datasheet_vector` | chip-id gate, calibration decode, forced-mode config, datasheet vector → 25.08 °C / 100653.25 Pa, humidity consistency vector 82.2861 % |
| `test_bme280_rejects_bad_chip_id` | chip-id gate: BMP280 (0x58) → begin fails |
| `test_telemetry_stage_baro_rh_roundtrip` | `stage`/`baro`/`rh` serialize → deserialize; plausibility bounds (stage > 100 m, baro < 300 hPa, rh > 100 % rejected) |
| `test_sensor_manager_stage_math` | end-to-end manager: probe + baro healthy, stage = 306 mm from the verified vectors, fault bits correct, baro/rh surfaced |

**Build gates (re-run after the change):** native **27/27 PASS** · ESP32-S3 build **SUCCESS** — RAM 7.5 % (24,612 B), Flash 13.8 % (460,225 B) — up from 13.6 % by the new code.

## 6. Limitations (documented, not hidden)

1. **No physical HIL measurement** — the drivers are verified at the protocol/math level against datasheet vectors and mocks; real-silicon verification is the bench phase (`V1_BENCH_PROTOTYPE_PLAN.md`, I2C scan + loopback). P1-3 remains open.
2. **Constant water density (ρ = 1000 kg/m³)** — the architecture doc's ρ(T) correction is simplified to freshwater constant; residual temperature error < ~0.5 % and the install datum absorbs the systematic offset. A temperature-compensated ρ(T) is a P3 improvement.
3. **No humidity datasheet dump** — the humidity vector is formula-consistency (see §2); the formula itself is the canonical Bosch int32 math.
4. **10 m probe cable I2C integrity** — unverified until the G5 bench test (100 kHz, 2.2 kΩ pull-ups).
5. **Alarm-source selection** — the alarm path still keys on the ultrasonic `waterLevelMm`; switching the primary alarm source to probe `stageMm` (with the install datum) is a documented follow-on product decision, not a driver defect.
6. **`Wire` shared-bus serialization** — the superloop calls the drivers in sequence; a future RTOS port must serialize access to the shared I2C bus.

## 7. Impact on the blocker register

- **P1-1 (MS5837/BME280 drivers) — RESOLVED in code.** Procurement gate lifted for BOM rows #15/#18 (`docs/FINAL_PROCUREMENT_PACKAGE.md`); `BOM_FINAL.md` P1-1 note superseded (see `docs/BLOCKER_STATUS_MATRIX.md`).
- `docs/SENSOR_DRIVER_READINESS.md` statuses updated: both sensors **[IMPLEMENTED][TESTED]**.
- `docs/TELEMETRY_PIPELINE_AUDIT.md` gaps G16/G17 closed: stage data now flows end-to-end.
