# SENSOR_CALIBRATION_GUIDE — Bench and Field

**Rev B0 · 2026-08-15 · Companion: `docs/HARDWARE_INTEGRATION_GUIDE.md` §3 Stage 5 (battery) and `docs/hardware/12_sensor_mounting.md` (datum math).**

Calibrate in this order: **ADC → IMU → ultrasonic → baro → pressure probe → stage datum.** Each step's output feeds the next.

---

## 1. ADC calibration (battery + solar) — 15 min

Firmware constants (`power_manager.h`): battery `6.2f / 4095.0f` (FSR 6.2 V, 1:1 divider), solar `9.3f / 4095.0f` (FSR 9.3 V, 2:1 divider).

| Step | Procedure | Accept |
|---|---|---|
| 1.1 | DMM the actual battery voltage (e.g., 3.32 V) | — |
| 1.2 | `STATUS` reports battery V | within ±0.05 V |
| 1.3 | If off: adjust `ADC_CALIBRATION_BATTERY` so reported = measured at 3.2 V **and** 3.4 V (two-point check) | both match |
| 1.4 | Panel in sun: DMM panel Voc vs reported solar V | within ±0.2 V (verify the 2:1 divider — a 1:1 divider clips at 6.2 V) |
| 1.5 | Record both calibrated constants + divider ratios in the bring-up log | — |

> Do **not** calibrate to a single point — the curve is linear; two points catch divider errors.

---

## 2. IMU (MPU6050) — 10 min

| Step | Procedure | Accept |
|---|---|---|
| 2.1 | Flat, level bench: `STATUS` tilt | ≈ 0° ± 3° |
| 2.2 | On its side: tilt | ≈ 90° ± 3° |
| 2.3 | Field zero: buoy floating, still water, post-deployment → note the resting tilt offset (float may sit ±2° off-level) | record value; firmware alarm is > 30° — offset is far below threshold |

**Threshold reference (`movement_analyzer/README.md`):** STILL < 0.05 g variance, VIBRATING < 0.5 g, MOVING ≥ 0.5 g, TRANSPORTED = sustained MOVING > 10 min while radio should be idle. No recalibration needed between deployments if the board is not re-soldered.

---

## 3. Ultrasonic (JSN-SR04T-2.0) — 10 min

| Step | Procedure | Accept |
|---|---|---|
| 3.1 | Echo level: DMM on ECHO pin during a ping | ≤ 3.3 V (add divider if 5 V variant) |
| 3.2 | Stage target at 500 mm from transducer face | water value 500 ± 20 mm |
| 3.3 | Stage at 2000 mm | ± 30 mm |
| 3.4 | Freeboard datum: measure transducer-to-waterline distance at deployment, record as freeboard reference | — |

> Sensor reports distance to water surface **below the transducer**. Stage = transducer datum − freeboard (see §6).

---

## 4. Barometer (BME280) — 5 min

| Step | Procedure | Accept |
|---|---|---|
| 4.1 | Verify address 0x77 (SDO → 3V3) in I2C scan | 0x77 |
| 4.2 | Compare reported pressure against a known reference (phone barometer / METAR at same altitude) | ± 1 hPa |
| 4.3 | RH sanity in sealed box after assembly | climbs slowly, no sudden jump (sudden jump = water entry — this is the ingress alarm, not a calibration) |

---

## 5. Pressure probe (MS5837-30BA01) — 20 min

| Step | Procedure | Accept |
|---|---|---|
| 5.1 | I2C scan | 0x76 |
| 5.2 | Air: P ≈ ambient (≈ 1013 hPa at sea level) | ± 3 hPa vs BME280 at same moment |
| 5.3 | Submerge probe at known depth, e.g., 1.00 m in a bucket/column | P = P_atm + ρgh → ≈ 98.1 hPa above air reading ± 5 hPa |
| 5.4 | 10 m cable: submerge probe while reading on buoy end | no I2C errors logged, values stable (bench test of cable integrity) |
| 5.5 | Silt/burial check: rest probe on bottom of bucket | reading consistent with water depth, not wedged |

**Pressure → stage:** `stage = (P_abs − P_atm) / (ρ·g)` with ρ ≈ 1000 kg/m³ fresh water, g = 9.81. `P_atm` is read from BME280 **at the same cycle** — this is why the baro is on the board (see `02_bill_of_materials.md` #18).

---

## 6. Stage datum math (field calibration) — 10 min

From `12_sensor_mounting.md`:

| Quantity | Measure | Use |
|---|---|---|
| Probe depth below surface | tape, at deployment | converts pressure → absolute stage |
| Transducer freeboard | tape, at deployment | converts ultrasonic → freeboard |
| Baro offset | both sensors at same time | P_abs → P_gauge |

**Check at deployment:** manual gauge at a nearby staff gauge ± 20 mm vs firmware stage. If off, adjust the probe-depth datum (not the pressure math).

---

## 7. Calibration record

Log into `field-tests/test_log_template.md`: ADC constants + divider ratios, IMU offsets, echo level, ultrasonic two-points, baro reference, probe two-points, deployment datum measurements, staff-gauge cross-check. **Every field deployment re-does §6 only** (datum); full §1–5 is a bench/bring-up activity.
