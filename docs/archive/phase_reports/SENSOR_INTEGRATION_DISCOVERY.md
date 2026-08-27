# SENSOR INTEGRATION DISCOVERY — G16/G17 Sensor Stack Mission (Phase 1)

**Date:** 2026-08-17 · **Author:** Lead Embedded Firmware Engineer / Independent Technical Auditor
**Purpose:** locate the telemetry, packet, sensor framework, existing driver patterns, mocks, and tests that the G16 (MS5837) and G17 (BME280) integration reuses — so no duplicate architecture is created.
**Status:** discovery complete; the implementation that followed it is documented in `docs/SENSOR_STACK_COMPLETION_REPORT.md` and `docs/SENSOR_IMPLEMENTATION_REPORT.md`.

---

## 1. The sensor → telemetry → packet → radio path (as found)

| Stage | File | Role |
|---|---|---|
| Sensor framework | `firmware/src/sensor_manager.{h,cpp}` | Owns all sensors; cached values + fault bits; `begin()` then `readSensors()` per cycle |
| Telemetry manager | `firmware/src/telemetry_manager.{h,cpp}` | Builds the `TelemetryData` struct from `SensorManager` accessors each wake cycle (`scheduleSleep` → `enterDeepSleep` loop) |
| Packet manager | `firmware/src/packet_manager.{h,cpp}` | JSON mesh frame codec (`stage`, `baro`, `rh`, …); plausibility validation (`validateTelemetry`); fault-bit packing into `fault` byte |
| Routing layer | `firmware/src/lora_manager.cpp` | `processMeshRouting()` forwards JSON frames; hop budget `MESH_MAX_HOPS = 5` (aligned 2026-08-16) |
| Radio layer | `firmware/src/lora_manager.{h,cpp}` | RadioLib SX1262 (SPI), `sleep()` before deep sleep (G10) |
| Gateway | `firmware/src/main.cpp` | Serial printer (UART 115200); no radio bridge — documented limitation, unchanged by this mission |

**Key discovery — the framework already had a single read-cycle discipline:** `SensorManager::readSensors()` runs one acquisition pass, sets `FAULT_*` bits in `packet_manager.h` for any failed/absent sensor (**never fabricated data — G4 discipline**), and `TelemetryManager` copies accessor values into the struct. G16/G17 plugged into this existing cycle; no new architecture was introduced.

## 2. Fault-bit convention (reused, not duplicated)

Defined once in `firmware/src/packet_manager.h`:

| Bit | Constant | Meaning |
|---|---|---|
| 0x01 | `FAULT_SENSOR` | Ultrasonic init/acquisition failure |
| 0x02 | `FAULT_IMU` | MPU6050 init/acquisition failure |
| 0x40 | `FAULT_PROBE` | **MS5837** init/acquisition failure (G16 — added by this mission) |
| 0x80 | `FAULT_BARO` | **BME280** init/acquisition failure (G17 — added by this mission) |

Propagation: `SensorManager::readSensors()` sets the bits → `getFaultFlags()` → `TelemetryManager` → `packet.fault` on the wire → `validateTelemetry()` rejects frames whose bits are inconsistent with valid values. A missing or failed sensor is **flagged**, never zero-filled as if healthy.

## 3. Existing driver patterns (reused)

1. **Adafruit MPU6050 (library)** — used via the Arduino lib in `sensor_manager.cpp`; native harness provides `firmware/test/mocks/Adafruit_MPU6050.h`.
2. **JSN-SR04T (direct GPIO)** — in `sensor_manager.cpp` (10 µs trigger, echo pulse, 30 ms timeout, `FAULT_SENSOR`).
3. **GPS (direct UART)** — `firmware/src/gps_interface.*` + NMEA parser; optional V1.1 hardware.

**Pattern applied to G16/G17:** self-contained drivers in `firmware/src/drivers/` with **zero external libraries** (no Wire-dependent lib in the repo's libdeps), a `#if defined(TARGET_ESP32) … #else mocks/…` include switch exactly like `sensor_manager.h`, `begin()` returning false on gate failure (CRC-4 / chip-id), `read()` returning false on I2C failure, and accessor getters. This matches the repo rule "verify a library is already used before employing it" — no new dependency was added.

## 4. Mocks and the native harness

- `firmware/test/mocks/Arduino.h`, `Adafruit_MPU6050.h`, `RadioLib.h` — pre-existing.
- **`firmware/test/mocks/Wire.h` (added by this mission)** — a scripted `MockWire`: records every written byte (`wroteByte()`), serves a test-seeded FIFO response queue, and returns 0xFF on an empty queue so drivers take the **failed-transaction path** (mirrors I2C NACK/timeout). This is what makes the sensor-disconnect / bus-silent tests possible without hardware.
- Harness: `firmware/test/test_native.cpp` (Unity) + `firmware/test/run_native_msvc.bat` (MSVC, no gcc needed on host).

## 5. Tests discovered (pre-mission baseline → current)

- Pre-mission: **20 native tests** (radio, power, packet codec, recovery, geofence, …).
- Current: **27 native tests** — the 7 added by this mission are listed in `docs/SENSOR_STACK_COMPLETION_REPORT.md` §4.
- Simulation suite (`simulation/test_simulator.py`): 127 asserts, unaffected (mesh-level, no sensor model) — re-run green.

## 6. Configuration touch-points

- `TelemetryManager` constructor sets `_sensorMgr.setSensorHeightMm(3000)` (install height default).
- `SensorManager::setStageDatumMm()` — install-time field zero for stage; not yet read from config flash (default 0) — **documented follow-on**, not a defect.
- No new config keys were required for G16/G17 (I2C bus `Wire.begin(SDA, SCL)` uses the existing HAL pins `HAL::I2C_SDA` / `HAL::I2C_SCL`).

## 7. Discovery conclusion

No duplicate architecture exists: the G16/G17 drivers reuse the established fault-bit, read-cycle, mock, and include-switch patterns. All integration points are single-owned (sensor_manager → telemetry_manager → packet_manager), and the added fields (`stageMm`, `baroPa`, `humidityPct`) are serialized, validated, and traceable (`docs/TELEMETRY_TRACEABILITY_MATRIX.md`).
