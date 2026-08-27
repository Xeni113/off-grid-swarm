# Hardware Integration Guide — Off-Grid Swarm V0/V1

**Date:** 2026-08-15
**Goal:** Assemble a node from parts and prove every interface in one bench session, so hardware integration is a **validation task**, not a design task. Companion docs: `docs/V1_HARDWARE_ARCHITECTURE.md`, `docs/hardware/*` (15-file deployment package), `hardware/archive/README_V0.md`.

> **Before you build:** read `hardware/archive/README_V0.md` §3 (Vext polarity — **HIGH=ON**, resolved gap G6) and `docs/hardware/08_protection_circuitry.md`. A polarity error powers the sensors off, not on.

---

## 1. Wiring tables (authoritative pin map)

Source of truth: `firmware/include/hal_interface.h` (matches `docs/architecture.md` and `hardware/archive/README_V0.md` §2).

### 1.1 ESP32-S3 ↔ SX1262 (SPI + control)

| SX1262 pin | ESP32-S3 GPIO | Notes |
|---|---|---|
| NSS (CS) | 8 | SPI chip select |
| SCK | 9 | SPI clock |
| MOSI | 10 | SPI data out |
| MISO | 11 | SPI data in |
| NRESET | 12 | hardware reset |
| BUSY | 13 | busy line (RTC-capable) |
| DIO1 | 14 | interrupt (RTC-capable; V1 wake source) |
| VCC | 3.3 V always-on | radio must be commanded to sleep by firmware |
| GND | GND | |

### 1.2 Sensors (VEXT-switched rail)

| Sensor | Signal | ESP32-S3 GPIO / bus | Power |
|---|---|---|---|
| MPU6050 | SDA | 4 (I2C) | VEXT |
| MPU6050 | SCL | 5 (I2C) | VEXT |
| MPU6050 | VCC | — | VEXT (0x68) |
| JSN-SR04T-2.0 | TRIG | 6 | VEXT |
| JSN-SR04T-2.0 | ECHO | 7 | VEXT — **verify echo ≤ 3.3 V** (ESP32-S3 GPIOs are not 5 V tolerant; add a divider if the variant echoes at 5 V) |

### 1.3 Power & telemetry

| Signal | ESP32-S3 GPIO | Divider (firmware assumes) | FSR |
|---|---|---|---|
| Battery ADC | 2 | **1 MΩ / 1 MΩ** (1:1; 100 kΩ-class OK at bench) | 6.2 V |
| Solar ADC | 1 | **2 MΩ / 1 MΩ** (2:1; 200 kΩ/100 kΩ OK at bench) | 9.3 V |

> Audit 2026-08-16: ratios are firmware-locked (`power_manager.h` FSR 6.2/9.3 V); resistor *values* are a leakage-vs-noise trade — 1 MΩ-class preferred for sleep leakage (see `02_bill_of_materials.md` #13, `PIN_MAPPING.md` §3).
| Vext gate | 15 | P-MOSFET + N-MOS inverter (HIGH=ON) | — |

---

## 2. Startup sequence (what the firmware does on power-up)

1. Serial @ 115200 baud; banner.
2. `ConfigManager.begin()` → NVS load; **first boot derives `N<12-hex>` node ID from eFuse MAC** and persists it.
3. `PowerManager.begin()` → VEXT configured, rail held off.
4. Alarm latch restored from NVS.
5. VEXT on → `SensorManager.begin(false)` → MPU6050 probe; JSN pins configured. IMU absence = `FAULT_IMU`, not fatal.
6. `LoRaManager.begin(...)` → SX1262 init @ config frequency (**default 865.5 MHz — V1 India SRD band**, 865–867 MHz). Failure = sensing-only mode (`FAULT_RADIO`), **not a brick**.
7. Immediate report, 3 s RX window, then deep sleep until the next interval.
8. Init/config failure → deep-sleep retry loop (30 s), never `while(true)`.

**Provisioning** (USB serial): `NODE=BB07`, `FREQ=865.5`, `TX=300000`, `ALARM=30000`, `THRESH=200`, `PWR=22`, `SF=9`, `SIM=0`, `SAVE`, `STATUS`, `RESET`.

---

## 3. Bench bring-up procedure (Milestone A)

### Stage 0 — Bench setup
- Power node from a **bench supply at 3.3 V** (not battery first); current-limited (100 mA) for the first power-on.
- Flash: `cd firmware && python -m platformio run -e esp32s3-devkitc-1`, then upload `firmware.bin`.

### Stage 1 — Serial / identity
- [ ] Boot banner prints; `STATUS` command works.
- [ ] Node ID is `N` + 12 hex, **identical across resets**.
- [ ] No reset loop; deep-sleep retry path not entered on a healthy boot.

### Stage 2 — Vext rail
- [ ] With sensor VCC measured at the rail: `SIM=0` + `STATUS` shows VEXT high when sampling.
- [ ] After the RX window, rail reads 0 V (sleep). **Measure the sleep current of the whole node**: target ≤ 30 µA per V1 (the 15 µA repo figure is a target, not an acceptance result — measure with an ammeter across the bench supply).

### Stage 3 — Sensor validation checklist
- [ ] MPU6050: `STATUS` → no `FAULT_IMU`; tilt ≈ 0° flat, ≈ 90° on its side (±3°).
- [ ] JSN-SR04T: stage a known distance (e.g., 500 mm from sensor face); water value within ±20 mm.
- [ ] **Fault injection:** disconnect the ultrasonic → next payload carries `fault` bit 0x01 (**not** water=0 "dry"). Reconnect → fault clears. Repeat for the IMU (0x02).
- [ ] Echo level: measure ECHO high level vs 3.3 V; if > 3.3 V, add the divider and retest.

### Stage 4 — Radio validation checklist
- [ ] Two nodes 1–2 m apart: `STATUS` shows `radioOk=1`; each node's telemetry reaches the second node's serial RX line (or a serial gateway) with RSSI/SNR printed.
- [ ] Forwarding: 3-node chain — BB1 → BB2 → BB3 → gateway; packet arrives with `hops` incremented per hop and RSSI per hop in logs.
- [ ] Duplicate frames are dropped (send twice; second is discarded).
- [ ] `PWR=22` TX draws the expected current (~120 mA transient).
- [ ] TX-failure path: temporarily remove the antenna — broadcast fails, retry is logged, node stays alive.

### Stage 5 — Battery validation checklist
- [ ] Run from LiFePO4 (3.2 V nominal): `STATUS` battery % tracks a multimeter within ±5 points **after calibration** (see below).
- [ ] ADC calibration: measure cell voltage with a meter; adjust `ADC_CALIBRATION_BATTERY` in `power_manager.cpp` so reported = measured at 3.2 V and 3.4 V.
- [ ] Deep-discharge protection: at ~3.0 V the node enters CRITICAL (hourly wake, no TX); at < 3.0 V BROWNOUT_GUARD (no VEXT/radio). Verify no threshold-flap reset loop.
- [ ] Charging telemetry: solar panel in sun → `solar` mV > 0 and `charge=1` in payload.

### Stage 6 — Endurance
- [ ] 24 h soak, 2 nodes + serial gateway; log every RX line; count packets per node.
- [ ] Deliverability: > 90% of transmissions received at the gateway (per node).

---

## 4. GPS validation

**GPS is an optional V1.1 add-on — not in the V1 BOM.** The firmware *does* ship a GPS driver (`firmware/src/asset_protection/gps_interface.{h,cpp}` + NMEA parser) and a geofence manager that consumes fixes (pins 47/48, UART1 @ 9600). Without GPS hardware fitted, `GpsInterface::poll()` returns false and the geofence reports **UNKNOWN** — the system still detects theft/drift from IMU + neighbor/RSSI evidence.

- To validate with GPS fitted: wire a module per `docs/hardware/BOM_FINAL.md` §4 and `docs/hardware/PIN_MAPPING.md` §1, then check a valid fix appears in telemetry and the geofence transitions INSIDE → BREACH when moved beyond the allowed radius (`docs/ASSET_PROTECTION_THREAT_MODEL.md`).
- To validate without GPS: confirm `STATUS` shows no fault and the geofence stays UNKNOWN without ever falsely breaching.
- The V0-era statement that "the firmware has no GPS driver" is obsolete; the hardware itself remains an optional V1.1 line item pending field data (`FIELD_TRIAL_EXECUTION_GUIDE.md`).

---

## 5. Bring-up record

Copy `field-tests/test_log_template.md` and record: build hash, node IDs, RSSI/SNR per link, sleep current, battery curve points, echo level, Vext polarity observed, and every fault-injection result. These numbers feed `docs/hardware/06_battery_life.md` verification and the research validation plan.
