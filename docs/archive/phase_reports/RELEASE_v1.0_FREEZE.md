# RELEASE v1.0 — FREEZE

**Date:** 2026-08-15 · **Mode:** RELEASE FREEZE — features and architecture are frozen as of this date.
**Rule:** every statement below references a source file. No new assumptions were introduced.
> **HISTORICAL SNAPSHOT** — "20/20 native" herein reflects 2026-08-15; the release freeze has since been superseded by the 2026-08-16/17 audits. Current: native **27/27**, sim **127/127**, ESP32 build SUCCESS — see `docs/BLOCKER_STATUS_MATRIX.md` / `TEST_RESULTS.md`.

---

## 1. Final BOM

**Source of truth (ordering):** `docs/hardware/BOM_FINAL.md` (Rev B0).
**Source of truth (design, per-line justification / alternatives / failure modes):** `docs/hardware/02_bill_of_materials.md` (Rev A0).

Frozen content (from `BOM_FINAL.md` §2, §3, §4, §5):

- **Node A (base V1):** 28 line items, **≈ $85.50/node 1-off** — ESP32-S3-WROOM-1-N8, carrier PCB (ENIG 2-layer), SX1262 865–868 MHz, SMA 865–868 MHz whip, TVS pair, 2× LiFePO4 18650 3200 mAh (6400 mAh), PCM + 3 A PTC, TPS61023 boost, CN3152 charger, 6 V/2 W PET panel, DMG2305 + 2N7002 Vext gate, ADC divider set (battery 1:1, solar 2:1), SS34 + 6.8 V TVS, MS5837-30BA01 probe, JSN-SR04T-2.0, MPU6050, BME280, IP68 box, 3 glands, Gore vent, desiccant, conformal coating, HDPE float, 316 SS mast/bracket, mooring kit, zinc anode, wiring/USB-C/misc.
- **Bench rig (one-time):** `BOM_FINAL.md` §3 — DevKitC-1, breadboard, bench PSU, µCurrent/ammeter, multimeter, USB-C cables.
- **Build kit:** 3 node kits + 1 gateway + spares (10 %), ≈ **$454** (`BOM_FINAL.md` §1, `PROCUREMENT_GUIDE.md` §5).
- **V1.1 optional add-on (+$7.50/node):** reed switch, recovery LED, buzzer, GPS (`BOM_FINAL.md` §4). **Not part of the frozen V1 base build.**
- **V0 BOM retired:** `hardware/bill_of_materials.md` and `hardware/README.md` (V0) are archived under `hardware/archive/` with do-not-purchase banners; `hardware/README.md` is now a pointer to `docs/hardware/`.
- **Procurement procedure:** `docs/hardware/PROCUREMENT_GUIDE.md` (2-wave ordering, dual-sourcing, receiving inspection §4).

---

## 2. Final pin map

**Source of truth:** `firmware/include/hal_interface.h` (frozen ESP32-S3 branch).
**Authoritative table:** `docs/hardware/PIN_MAPPING.md` (Rev B0). Cross-checked consistent with `docs/hardware/WIRING_DIAGRAMS.md`, `docs/hardware/03_pcb_block_diagram.md` §3, and `docs/HARDWARE_INTEGRATION_GUIDE.md` §1 (audit-verified 2026-08-15).

| Function | GPIO | Notes |
|---|---|---|
| SX1262 NSS / SCK / MOSI / MISO | 8 / 9 / 10 / 11 | SPI |
| SX1262 RESET / BUSY / DIO1 | 12 / 13 / 14 | DIO1 = RTC wake-capable |
| JSN-SR04T TRIG / ECHO | 6 / 7 | Vext rail |
| MPU6050 / MS5837 / BME280 SDA | 4 (I2C) | 0x68 / 0x76 / 0x77 |
| MPU6050 / MS5837 / BME280 SCL | 5 (I2C) | — |
| Battery ADC | 2 (ADC1_CH1) | 1:1 divider, FSR 6.2 V |
| Solar ADC | 1 (ADC1_CH0) | **2:1 divider, FSR 9.3 V** |
| Vext gate | 15 | **HIGH = ON** (G6) |
| V1.1: enclosure switch / LED / buzzer / GPS | 16 / 18 / 21 / 47–48 | proposed, gated by hardware presence |

I2C addresses frozen: **MPU6050 0x68 · MS5837 0x76 · BME280 0x77** (SDO→3V3) — verified across `03_pcb_block_diagram.md` §3, `PIN_MAPPING.md` §2, `BOM_FINAL.md`, `WIRING_DIAGRAMS.md` §3.

---

## 3. Final firmware version

**Version identity:** the working tree at 2026-08-15 (no in-firmware version constant exists — see §6 Known Limitations). Frozen by its defining state:

| Attribute | Value | Source |
|---|---|---|
| Target env | `esp32s3-devkitc-1` (ESP32-S3, Arduino framework) | `firmware/platformio.ini` |
| Build | **PASS** (RAM ~6.5 %, Flash ~11 %) | `TEST_RESULTS.md` |
| Native unit tests | **20/20 PASS** (MSVC runner) | `TEST_RESULTS.md`, `firmware/test/test_native.cpp`, `firmware/test/run_native_msvc.bat` |
| Default frequency | **865.5 MHz** (V1 India SRD band) | `firmware/src/config_manager.cpp` (`_config.loraFrequency = 865.5f`) |
| Default cadence | TX 300000 ms · alarm 30000 ms | `firmware/src/config_manager.cpp` |
| Energy classification | HEALTHY ≥3.25 / CONSERVE 3.10–3.25 / CRITICAL <3.10 / BROWNOUT_GUARD <3.00; exits 3.15/3.10 | `firmware/src/power_manager.h` |
| Energy cadence | HEALTHY 5 min · alarm 30 s · CONSERVE 15 min · CRITICAL 1 h | `firmware/src/telemetry_manager.cpp` (`selectIntervalMs`) |
| Fault flags | 0x01 ultrasonic · 0x02 IMU · 0x04 radio · 0x08 low-battery · 0x10 tamper · 0x20 geofence | `firmware/src/packet_manager.h` |
| Provisioning | NODE/FREQ/TX/ALARM/THRESH/PWR/SF/SIM/SAVE/STATUS/RESET + SET GEOFENCE + BEACON | `firmware/src/telemetry_manager.cpp` |
| Asset protection | tamper, geofence, movement, recovery, node-recovery DB, battery-recovery, GPS (gated) | `firmware/src/asset_protection/` |
| No-sim-data guarantee | `simulatedMode = false` default | `firmware/src/config_manager.cpp` |

**Normative caveat (frozen):** this is the **Arduino JSON prototype** — `docs/FIRMWARE_ARCHITECTURE.md` declares it "must not be extended for V1"; the ESP-IDF V1 binary-protocol port is **not** part of this freeze (see §6).

---

## 4. Final power assumptions

| Assumption | Value | Source |
|---|---|---|
| Chemistry window | 2.8 V (0 %, firmware cutoff) – 3.4 V (100 %); PCM 2.5 V UVP | `firmware/src/power_manager.h`, `docs/hardware/06_battery_life.md` |
| Topology | 2× LiFePO4 18650 3200 mAh parallel → PCM → 3 A PTC → TPS61023 boost 3.3 V | `docs/hardware/04_power_architecture.md`, `02_bill_of_materials.md` #6–9 |
| Sleep current target | **≤ 30 µA** (unmeasured — bench item) | `docs/hardware/04_power_architecture.md`, `HARDWARE_INTEGRATION_GUIDE.md` §3 Stage 2 |
| Daily load | ≈ 32 mAh/day at 5-min cycle | `docs/hardware/04_power_architecture.md` (row "Total") |
| Solar | 6 V / 2 W PET panel, chain efficiency 0.58, harvest margin 8–37× | `docs/hardware/05_solar_sizing.md` |
| Endurance | 200 days nominal / 153 days derated zero-solar; **6-month mandate requires solar** | `docs/hardware/06_battery_life.md` |
| Charging | CN3152, 3.65 V termination, ≈ 400 mA; CN3791 MPPT upgrade path | `docs/hardware/07_charging_architecture.md` |
| Protection layers | firmware 2.8 V → PCM 2.5 V → 3 A fuse; 12-row fault matrix | `docs/hardware/08_protection_circuitry.md` |
| Vext polarity | GPIO15 HIGH = ON (G6 resolved) | `hardware/README.md` (pointer), `WIRING_DIAGRAMS.md` §4 |
| ADC FSR | battery 6.2 V (1:1) · solar 9.3 V (2:1) | `firmware/src/power_manager.h` constants `6.2f/4095`, `9.3f/4095` |

**Known discrepancy (frozen, not a new assumption):** the sim uses 15 µA sleep and no solar (`simulation/mesh_simulator.py` constants) — AUDIT_FINAL P2-3.

---

## 5. Open risks (frozen list, from `AUDIT_FINAL.md` + `HARDWARE_GO_NO_GO_REPORT.md`)

| # | Risk | Class | Source |
|---|---|---|---|
| R1 | Sleep current unmeasured (target ≤ 30 µA); endurance claim rests on it | bench gate | `HARDWARE_GO_NO_GO_REPORT.md` §3 condition 1, `FIRST_POWER_ON_CHECKLIST.md` §2 |
| R2 | ADC attenuation not set in firmware; docs claim 11 dB | P2-2 | `AUDIT_FINAL.md` P2-2, `power_manager.cpp` |
| R3 | JSN-SR04T echo voltage UNKNOWN (5 V vs 3.3 V variant) | G5 bench | `02_bill_of_materials.md` §6, `SENSOR_CALIBRATION_GUIDE.md` §3 |
| R4 | I2C integrity over 10 m probe cable UNKNOWN | G5 bench | `02_bill_of_materials.md` §6, `SENSOR_CALIBRATION_GUIDE.md` §5 |
| R5 | Sim collision-bound multi-hop delivery; topology SPOF at BB04 | design input | `SIMULATION_VALIDATION_REPORT.md` §6, `AUDIT_FINAL.md` P2-4/P2-5 |
| R6 | Sim flood current 0.5 m/s vs 2.5 m/s anchor design | planning param | `AUDIT_FINAL.md` P2-6, `ANCHOR_AND_TETHER_DESIGN.md` |
| R7 | ESP-IDF V1 port pending; prototype-scoped validation only | architecture | `AUDIT_FINAL.md` P1-1, `FIRMWARE_ARCHITECTURE.md` |
| R8 | No encryption / MIC / replay window in prototype firmware | security | `docs/SECURITY_GAP_REPORT.md` (V1 spec rows 🟡), `AUDIT_FINAL.md` P1-1 |

---

## 6. Known limitations (frozen, from audit + security + validation reports)

1. **Firmware is the Arduino JSON prototype** — ESP-IDF V1 binary protocol (frames, hop ACK, MIC, anti-replay, CSMA, FADCR port) does not exist. `docs/FIRMWARE_ARCHITECTURE.md`, `docs/MESH_READINESS_REPORT.md`, `AUDIT_FINAL.md` P1-1.
2. **No payload encryption** in the prototype — frames are plaintext JSON. `docs/SECURITY_GAP_REPORT.md`.
3. **FADCR is simulation-only** — not wired into firmware routing; the sim's sustained scenario forwards by flooding. `SIMULATION_VALIDATION_REPORT.md` §8, `simulation/mesh_simulator.py` (`handle_tx_done`).
4. **Hop-budget contradiction unresolved**: `lora_manager.cpp:111` hardcodes `hops >= 5` vs `MESH_MAX_HOPS = 8` (`packet_manager.h:27`) vs sim `MAX_HOPS = 5`. `AUDIT_FINAL.md` P2-1. (Frozen as open — release freeze does not fix.)
5. **Sim medium model is receiver-busy-collision only** (optimistic) and **cannot discriminate distance loss**; sim energy is no-solar / 15 µA. `SIMULATION_VALIDATION_REPORT.md` §2, §8.
6. **No in-firmware version constant** — release identity is the working-tree state; `TEST_RESULTS.md` records gates, not a build hash.
7. **GPS / enclosure switch / LED / buzzer** are optional V1.1 — firmware ships the drivers, hardware is not in the V1 BOM. `BOM_FINAL.md` §4, `HARDWARE_INTEGRATION_GUIDE.md` §4.
8. **6-month endurance holds only with the solar chain** (153 derated zero-solar days < 180). `06_battery_life.md`, `AUDIT_FINAL.md` P3-1.
9. **Historical docs carry stale V0 claims** (915 MHz, "no provisioning", $33.75) — dated artifacts, not current state. `AUDIT_FINAL.md` P3-5.

---

## 7. Bench validation checklist (frozen)

**Source:** `docs/hardware/FIRST_POWER_ON_CHECKLIST.md` (6 sections, exit criteria) + `docs/HARDWARE_INTEGRATION_GUIDE.md` §3 + `HARDWARE_GO_NO_GO_REPORT.md` §3.

| # | Item | Acceptance | Source |
|---|---|---|---|
| B1 | Boot banner + stable node ID across resets | N + 12 hex identical | `FIRST_POWER_ON_CHECKLIST.md` §1 |
| B2 | 3V3 rail 3.30 V ± 0.05 V; Vext HIGH=ON while sampling, 0 V in sleep | DMM | `FIRST_POWER_ON_CHECKLIST.md` §2 |
| B3 | **Sleep current ≤ 30 µA** (ammeter) | ≤ 30 µA | `FIRST_POWER_ON_CHECKLIST.md` §2 (project-critical) |
| B4 | ADC calibrated two-point; **attenuation verified/set** (R2) | battery & solar match DMM | `SENSOR_CALIBRATION_GUIDE.md` §1, `AUDIT_FINAL.md` P2-2 |
| B5 | I2C scan 0x68 / 0x76 / 0x77 | all present | `FIRST_POWER_ON_CHECKLIST.md` §3 |
| B6 | Ultrasonic staged 500 mm ± 20 mm; **echo ≤ 3.3 V** (R3) | within tolerance | `SENSOR_CALIBRATION_GUIDE.md` §3 |
| B7 | Fault injection: dead ultrasonic → bit 0x01, never "dry"; IMU → 0x02 | flags observed | `FIRST_POWER_ON_CHECKLIST.md` §3 |
| B8 | Probe-cable I2C integrity at 10 m (R4) | stable values, no errors | `SENSOR_CALIBRATION_GUIDE.md` §5 |
| B9 | Radio link 2 nodes: RSSI/SNR sane; dedup; hop increment; TX-failure survival | checklist green | `FIRST_POWER_ON_CHECKLIST.md` §4 |
| B10 | Battery staging 3.0/2.9 V → CRITICAL/BROWNOUT_GUARD, no reset loop | checklist green | `FIRST_POWER_ON_CHECKLIST.md` §5 |
| B11 | 24 h soak, 2 nodes + gateway: delivery > 90 % | per-node | `FIRST_POWER_ON_CHECKLIST.md` §6 |
| B12 | Charging telemetry: solar > 0, charge=1 in sun | observed | `FIRST_POWER_ON_CHECKLIST.md` §5 |

---

## 8. Field validation checklist (frozen)

**Source:** `docs/hardware/FIRST_FIELD_TEST_CHECKLIST.md` (4 phases + acceptance table).

| # | Item | Acceptance | Source |
|---|---|---|---|
| F1 | Pre-deployment: battery 100 %, seals/glands/vent, antenna, mooring rig, site survey + staff gauge | all green | `FIRST_FIELD_TEST_CHECKLIST.md` Phase 0 |
| F2 | Deployment: probe datum + freeboard measured; stage vs staff gauge ± 20 mm | ± 20 mm | Phase 1 |
| F3 | First TX confirmed at gateway; solar charging live | observed | Phase 1 |
| F4 | Delivery ratio over session > 90 % | > 90 % | Phase 2 |
| F5 | No resets; 5-min HEALTHY cadence; VEXT off in sleep | 0 resets | Phase 2 |
| F6 | Tamper drill: lid open → alert ≤ 30 s at gateway | alert seen | Phase 2, `ASSET_PROTECTION_TEST_PLAN.md` |
| F7 | Geofence drill (V1.1): breach alert beyond radius | alert seen | Phase 2 (V1.1 only) |
| F8 | Beacon drill (V1.1): BEACON ON/OFF | LED/buzzer strobes/stops | Phase 2 (V1.1 only) |
| F9 | Failure injection: probe pull → fault bit 0x01, node survives | visible flag | Phase 2 |
| F10 | Retrieval: enclosure bone-dry; battery delta ≤ 0.1 V; log completed | all green | Phase 3 |
| F11 | Acceptance criteria table (delivery %, resets, stage error, dry enclosure, drills) | all pass | Phase "Acceptance criteria" |

---

## 9. Freeze declaration

The V1.0 base node (BOM §1, pins §2, firmware §3, power §4) is **frozen as of 2026-08-15**. Open risks (§5), known limitations (§6), and both validation checklists (§7–§8) are part of the freeze so that any change to a frozen item requires an explicit un-freeze decision. Procurement may proceed per `PROCUREMENT_GUIDE.md`; deployment is gated on bench checklist B3 (sleep current) and B4 (ADC attenuation).
