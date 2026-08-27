# HARDWARE_FREEZE_REVIEW — Phase A

**Date:** 2026-08-17 · **Author:** Independent Technical Auditor (freeze-execution mission)
**Method:** repo-wide reference search (source, firmware, docs, hardware package, simulation) with per-claim evidence lines; classification tags `[VERIFIED]` / `[DOCUMENTED]` / `[IMPLEMENTED]` / `[TESTED]` / `[PARTIALLY IMPLEMENTED]` / `[MISSING]` / `[CONTRADICTION]` / `[UNVERIFIED CLAIM]`.
**Related:** `docs/CONTRADICTION_REPORT.md` (12 resolved findings) · `docs/V1_HARDWARE_ARCHITECTURE.md` (architecture candidate, **NOT FROZEN**) · `docs/hardware/BOM_FINAL.md` (ordering list) · `docs/HARDWARE_FREEZE_DECISION.md` (verdict).

---

## TASK A1 — Complete component reference survey

Every component class below was searched across the whole tree (source + docs + firmware, build artifacts excluded). All hits are inventoried; the **candidate sets** show every variant actually referenced anywhere in the repository.

### 1. MCU — ESP32 family

| Variant | Where referenced | Status |
|---|---|---|
| **ESP32-S3-WROOM-1-N8** (8 MB flash, no PSRAM) | `BOM_FINAL.md` row 1 ($3.50); `V1_HARDWARE_ARCHITECTURE.md` §1 decision + BOM; `hardware/01_final_hardware_architecture.md`; `hardware/03_pcb_block_diagram.md`; `hardware/README.md` | **[PROPOSED]** — single field selection; firmware builds for the S3 today |
| ESP32-S3 DevKitC-1 | `BOM_FINAL.md` §3 bench list; `platformio.ini` env `esp32s3-devkitc-1`; `README.md` | **[VERIFIED]** — bench bring-up only, explicitly not the field MCU |
| ESP32 (original), ESP32-S2, ESP32-C6, ESP32-P4 | `V1_HARDWARE_ARCHITECTURE.md` §9 comparison table | rejected alternatives only |
| Native host (MSVC) | `platformio.ini` `[env:native]` | test harness, not hardware |

**Build evidence:** `pio run -e esp32s3-devkitc-1` → **SUCCESS** (re-verified 2026-08-16; RAM 7.5 % = 24,444 B, Flash 13.6 % = 455,965 B) `[VERIFIED]`. Firmware pin authority: `firmware/include/hal_interface.h` (13 base pins + 4 proposed V1.1 pins) `[VERIFIED]`.

### 2. LoRa — SX1262 family

| Variant | Where referenced | Status |
|---|---|---|
| **SX1262** (chip) | `lora_manager.cpp` (RadioLib `SX1262` class); `MESH_PROTOCOL.md` (865.5 MHz baseline, SF9/BW125); `platformio.ini` (jgromes/RadioLib@^6.5.0) | **[IMPLEMENTED][BUILDS]** — no HIL evidence |
| **Waveshare SX1262 868M module** | `BOM_FINAL.md` row 3; `02_bill_of_materials.md` row 3; `V1_HARDWARE_ARCHITECTURE.md` §6 | **[DOCUMENTED]** — **selection AMBIGUOUS** (see A2-C1) |
| **Ebyte E22-900M30S** (SX1262 + 30 dBm PA, band 850–930 MHz) | `BOM_FINAL.md` row 3; `02_bill_of_materials.md` row 3; `V1_HARDWARE_ARCHITECTURE.md` §6; `CRITICAL_ISSUES…md` P3-4 | **[DOCUMENTED]** — **selection AMBIGUOUS** (see A2-C1) |
| SX1276/1278 (RFM95), LoRaWAN end-device | `02_bill_of_materials.md` row 3 alternatives column | rejected alternatives |
| SX1268 / LLCC68 / RA-01SH | **zero references** | not in scope |

Frequency history: V0 915 MHz → resolved to **865.5 MHz default, 865–867 MHz India SRD band** (`config_manager.cpp`, `MESH_PROTOCOL.md`) `[VERIFIED]`.

### 3. GPS / GNSS

| Variant | Where referenced | Status |
|---|---|---|
| **NEO-6M class** | `BOM_FINAL.md` §4 add-on kit ("NEO-6M / ATGM336H class") | **[DOCUMENTED]** — optional V1.1 add-on, **not in V1 BOM** |
| **ATGM336H class** | `BOM_FINAL.md` §4; `ASSET_PROTECTION_THREAT_MODEL.md` ("u-blox / ATGM336H", pins 47/48) | **[DOCUMENTED]** — same optional V1.1 kit |
| **u-blox CAM-M8Q** | `ENGINEERING_MATURITY_REPORT.md` §3.8 ("future: add a low-power GPS (e.g. u-blox CAM-M8Q)") | future suggestion only |
| NEO-8M / other GNSS | **zero references** | not in scope |

Driver: `firmware/src/asset_protection/gps_interface.{h,cpp}` + `nmea_parser.*` + `geofence_manager/` — **[IMPLEMENTED][TESTED]** (native tests `test_nmea_parser`, `test_geo_haversine_and_bearing`). Hardware is **[MISSING from V1]** by design (`HIG.md` §4: optional V1.1 add-on; geofence reports UNKNOWN without it). Pins 47/48 UART1 @ 9600 `[VERIFIED]`.

### 4. IMU

| Variant | Where referenced | Status |
|---|---|---|
| **MPU6050** (GY-521, I2C 0x68) | `BOM_FINAL.md` row 17; `platformio.ini` (adafruit/Adafruit MPU6050@^2.2.6); `sensor_manager.cpp` (begin/read, range 2G/250dps, 21 Hz filter); mock `test/mocks/Adafruit_MPU6050.h` | **[IMPLEMENTED][TESTED][BUILDS]** |
| LSM6DS3 | `01_final_hardware_architecture.md` alternatives ("cheaper IMU") | rejected |
| ICM20948 | **zero references** | not in scope |

### 5. Environmental / water sensors

| Variant | Where referenced | Status |
|---|---|---|
| **MS5837-30BA01** submersible probe (I2C 0x76) | `BOM_FINAL.md` row 15; `01/02_final…`; `V1_HARDWARE_ARCHITECTURE.md` §11.1; `12_sensor_mounting.md` | **[IMPLEMENTED][TESTED] since 2026-08-17** — `firmware/src/drivers/ms5837.{h,cpp}` (G16); native 27/27 incl. datasheet-vector math; purchase gate lifted |
| **BME280** baro/RH/temp (I2C 0x77, SDO→3V3) | `BOM_FINAL.md` row 18; `01_final_hardware_architecture.md`; `09_waterproofing.md` (RH ingress alarm); `04_power_architecture.md` (always-on rail) | **[IMPLEMENTED][TESTED] since 2026-08-17** — `firmware/src/drivers/bme280.{h,cpp}` (G17); datasheet-example math verified (25.08 °C / 100653.25 Pa) |
| BMP280 | `02_bill_of_materials.md` row 18 alternatives | **rejected** (loses RH ingress warning) |
| MS5611, MS5837-02BA | `02_bill_of_materials.md` rows 15/18 alternatives | rejected |
| JSN-SR04T-2.0 waterproof ultrasonic | `BOM_FINAL.md` row 16; `sensor_manager.cpp` (10 µs trigger, echo, 30 ms timeout, fault flag) | **[IMPLEMENTED][TESTED]** |
| 4–20 mA transmitter, radar | `02_bill_of_materials.md` row 15 alternatives | rejected (cost/robustness) |

### 6. Power system

| Component | Selection | Evidence | Status |
|---|---|---|---|
| Battery | **2× LiFePO4 18650 3.2 V 3200 mAh parallel = 6400 mAh / 20.5 Wh** | `BOM_FINAL.md` row 6; `06_battery_life.md` §1; `simulation/mesh_simulator.py:32` `NODE_BATTERY_MAH=6400` | **[VERIFIED BOM]** (V0 single 3200 mAh superseded/archived) |
| Solar panel | **6 V / 2 W PET marine laminate** | `BOM_FINAL.md` row 11; `06_battery_life.md`; `BUOYANCY_SURVIVAL_ANALYSIS.md` (0.4 kg) | **[VERIFIED BOM]** |
| Charge controller | **CN3152 LiFePO4 solar charger** (3.65 V termination) | `BOM_FINAL.md` row 10; `04_power_architecture.md`; `architecture.md` §2.3 | **[VERIFIED BOM]** |
| Boost | **TPS61023 3.3 V PFM** (2.8–3.4 V → 3.3 V) | `BOM_FINAL.md` row 9; `04_power_architecture.md`; `V1_HARDWARE_ARCHITECTURE.md` §6 | **[VERIFIED BOM]** |
| Peripheral gate | **DMG2305 P-FET + 2N7002 N-FET inverter** (VEXT rail) | `BOM_FINAL.md` row 12; `hardware/archive/README_V0.md` §2.2–2.3; `power_manager.cpp:18-22` | **[VERIFIED BOM][IMPLEMENTED]** |
| ADC dividers | battery 1:1 (FSR 6.2 V), solar 2:1 (FSR 9.3 V); 100 k/100 k or 1 M/1 M class | `BOM_FINAL.md` row 13; `PIN_MAPPING.md`; firmware FSR math | **[VERIFIED]** ratio firmware-locked |
| Protection | PCM (2.5 V UVP) + 3 A PTC + SS34 + 6.8 V TVS | `BOM_FINAL.md` rows 7/8/14 | **[VERIFIED BOM]** |

---

## TASK A2 — Contradiction table (freeze-relevant)

Only findings that affect a *purchase decision* are tabulated here. The 12 historical contradictions (V0 vs V1, 915 vs 865, battery capacity, divider ratios, test counts, endurance numbers) are resolved and catalogued in `docs/CONTRADICTION_REPORT.md`; none of them re-appear in the V1 package except C1 below, which this review now resolves.

| # | Component | Source A | Source B | Conflict | Resolution |
|---|---|---|---|---|---|
| **C1** | LoRa module | `BOM_FINAL.md` row 3: "SX1262 module 865–868 MHz **(Waveshare / Ebyte E22-900M30S)**" — two parts named for one BOM row | `V1_HARDWARE_ARCHITECTURE.md` §6: "Waveshare SX1262 LoRa (868 MHz variant) **or** Ebyte E22-900M30S" | One BOM row, two physically different modules (HAT-form Waveshare vs PA module E22-900M30S); also P3-4: "865–868 MHz module" is loose for the E22-900M30S (actual band 850–930 MHz) | **FROZEN HERE: Ebyte E22-900M30S, run at +22 dBm on 865–867 MHz** (A3). Waveshare HAT dropped. P3-4 description correction applied in this review. |
| **C2** | GPS module | `BOM_FINAL.md` §4: "NEO-6M / ATGM336H class" | `ASSET_PROTECTION_THREAT_MODEL.md`: "u-blox / ATGM336H"; `ENGINEERING_MATURITY_REPORT.md`: "u-blox CAM-M8Q" | Three names for an optional add-on | GPS is **out of V1 freeze scope** (V1.1 optional). Named class only: ATGM336H/NEO-6M-compatible NMEA @ 9600 on UART1 47/48. Selection finalized at the V1.1 gate. |
| **C3** | Radio operating state | `docs/architecture.md` §2.2: "SX1262 in internal deep sleep … Vext shut down" | shipped code pre-fix: no `sleep()` call, RX across deep sleep | Sleep-current claim contradicted code (P1-2, previous audit) | **RESOLVED in code** 2026-08-16: `telemetry_manager.cpp:179` `_loraMgr.sleep()` before `enterDeepSleep()`; re-verified 20/20 native + ESP32 build. **Measurement still pending (HIL).** |
| **C4** | Firmware runtime | `platformio.ini`: Arduino framework (`esp32s3-devkitc-1`) | `FIRMWARE_ARCHITECTURE.md`: "ESP-IDF/FreeRTOS target (V2)" | Two runtimes named for the same node | Not a hardware contradiction; V1 freeze binds to the **Arduino build that ships and builds today**; ESP-IDF is the documented V2 roadmap (banner on `FIRMWARE_ARCHITECTURE.md`). |
| **C5** | Panel construction | `hardware/archive/bill_of_materials_V0.md`: "monocrystalline 110×136 mm" | `BOM_FINAL.md` row 11: "6 V / 2 W PET marine laminate" | Same 6 V/2 W electrical spec, different construction/physical size | V0 archived/superseded; **PET marine laminate** is the V1 selection (float-environment durability). |
| **C6** | Battery pack | V0 BOM: single 3200 mAh | V1 package: 2×3200 mAh = 6400 mAh | Capacity mismatch | Resolved — V0 archived; 6400 mAh everywhere current (`BOM_FINAL` row 6, `06_battery_life.md`, sim `NODE_BATTERY_MAH=6400`). |

---

## TASK A3 — Final recommendations (one selection each)

Freeze basis: **the V1 buoy node** — `docs/V1_HARDWARE_ARCHITECTURE.md` + `docs/hardware/` 15-file package + `BOM_FINAL.md` — cross-checked against firmware and the build. Every choice below is the **only** selection named in this review; alternatives were rejected with reasons.

---

# FINAL MCU

**ESP32-S3-WROOM-1-N8** (8 MB flash, no PSRAM) on the custom carrier PCB; ESP32-S3 DevKitC-1 as bench-only.

- **Evidence:** `BOM_FINAL.md` row 1; `V1_HARDWARE_ARCHITECTURE.md` §1/§9 (ESP32-S3 wins on firmware compatibility + RTC-GPIO wake on the exact HAL pins BUSY/DIO1/VEXT use); firmware builds for `esp32s3-devkitc-1` **[VERIFIED — SUCCESS, RAM 7.5 %, Flash 13.6 %]**; the S3 has all 13 HAL pins on RTC-GPIO 0–21.
- **Rationale:** only variant with a building, tested firmware tree; 8 MB flash comfortably holds the current 456 KB image; no PSRAM needed (payloads < 200 B); the bare module removes the devkit's USB-serial + board-regulator parasitic draw (open item in the pole doc) and is the roadmap's Phase-2 form factor.
- **Risk:** bare-module bring-up requires the carrier PCB (P1-2 — **no schematic/Gerbers exist**). Mitigated: bench on DevKitC-1 first; `MESH_MAX_HOPS`/pin map identical between forms.
- **Procurement impact:** module is orderable today (LCSC/DigiKey); do **not** solder it until the carrier board exists — DevKitC-1 covers bench.

---

# FINAL LORA

**Ebyte E22-900M30S** (SX1262 + PA), configured for **865–867 MHz**, +22 dBm TX, SF9/BW125/CR4-5 per `MESH_PROTOCOL.md`.

- **Evidence:** named part of `BOM_FINAL.md` row 3; `V1_HARDWARE_ARCHITECTURE.md` §6.3 (run at +22 dBm); band 850–930 MHz per P3-4 note; RadioLib SX1262 driver builds **[VERIFIED]**.
- **Rationale:** the E22-900M30S is the only BOM-named module the repository specifies in operating detail (P3-4 band correction 850–930 MHz; "has +30 dBm PA — run at +22 dBm" in `02_bill_of_materials.md`; supply channel = Ebyte store, India-accessible) and it is a compact castellated module with SMA — the form the carrier's RF section (`03_pcb_block_diagram.md`: module + SMA pigtail on the board edge) and assembly guide (hand-solder with stencil) assume. The Waveshare 868M reference is a bare name in the BOM with **no repo specification of variant, band, form factor, or supply channel** — it cannot be procured against. The E22-900M30S is therefore the only freeze-able selection; the Waveshare line is dropped.
- **Risk:** PA is matched for the 900 MHz center; 865–867 MHz operation is inside the stated band but PA gain/efficiency at band edge is **[UNVERIFIED]** — mitigated by the G5 bench loopback (RSSI/SNR vs the 3 dBi whip) before any multi-unit order. E22 modules are widely cloned — buy from the Ebyte store or an authorized channel (`PROCUREMENT_GUIDE.md` §4).
- **Procurement impact:** 1× module for the bench rig is **safe to purchase now**; field quantity after the G5 loopback passes.

---

# FINAL GPS

**None in V1 — deferred to the optional V1.1 add-on kit.** When the add-on ships: an **ATGM336H / NEO-6M-compatible NMEA module** on UART1 (GPIO 47/48) @ 9600 baud.

- **Evidence:** `BOM_FINAL.md` §4 (optional V1.1, +$6.00); `HARDWARE_INTEGRATION_GUIDE.md` §4 (driver ships, hardware not in V1 BOM, geofence degrades to UNKNOWN); `ASSET_PROTECTION_THREAT_MODEL.md` (pins 47/48).
- **Rationale:** the V1 stage/tilt/health mission does not need absolute position; the firmware is designed to run GPS-less without false geofence breaches. Adding a receiver now would push a 3.3 V-sleep component onto the always-on rail and buy nothing V1 needs.
- **Risk:** a parted tether at 3 m/s is unrecoverable without a position datum (`ASSET_PROTECTION_THREAT_MODEL.md` risk 11) — accepted for V1, mitigated by IMU/RSSI drift evidence + recovery beacon; revisit at the V1.1 gate.
- **Procurement impact:** **do not purchase for V1**; the NEO-6M-vs-ATGM336H naming (C2) is resolved at the add-on gate.

---

# FINAL IMU

**MPU6050** (GY-521 breakout, I2C 0x68, 2 G / ±250 dps, 21 Hz filter).

- **Evidence:** `BOM_FINAL.md` row 17; `platformio.ini` `adafruit/Adafruit MPU6050@^2.2.6`; `sensor_manager.cpp` (begin/read + fault flag `FAULT_IMU`); mock `Adafruit_MPU6050.h`; native test `test_movement_analyzer_states` **[IMPLEMENTED][TESTED]**.
- **Rationale:** the only IMU with a shipped, tested driver and a build; 2.50 $/unit; tilt + motion-G feed the alarm and movement analyzer directly.
- **Risk:** low. Breakout variants (GY-521) can carry different pull-ups — verify 0x68 on the G5 I2C scan.
- **Procurement impact:** **safe to purchase now** (bench + field quantity).

---

# FINAL WATER SENSOR

**MS5837-30BA01** gel-filled submersible pressure probe (I2C 0x76) at the riverbed, cable-lashed to the mooring — **architecture-frozen; firmware gate lifted 2026-08-17**.

- **Evidence:** `BOM_FINAL.md` row 15; `V1_HARDWARE_ARCHITECTURE.md` §11.1 (stage math, field-zero to datum); `01_final_hardware_architecture.md` (a free-floating buoy cannot stage from ultrasonic); `12_sensor_mounting.md` (20–30 cm standoff). Driver **implemented + tested** 2026-08-17: `firmware/src/drivers/ms5837.{h,cpp}` (PROM CRC-4 gate, 30BA model, OSR8192, second-order math vs datasheet vector) — see `docs/SENSOR_IMPLEMENTATION_REPORT.md`.
- **Rationale:** absolute stage independent of buoy motion; gel-filled (no open port to foul); 30 bar never saturates; alternatives (4–20 mA transmitter, radar, MS5837-02BA) rejected in `02_bill_of_materials.md` row 15.
- **Risk:** selection's firmware dependency is resolved in code; I2C-over-10 m-cable integrity remains **[UNKNOWN]** (bench test planned, HIL).
- **Procurement impact:** **purchaseable** — the P1-1 gate is lifted (`docs/FINAL_PROCUREMENT_PACKAGE.md`); board-integrated row moved to "PURCHASE AFTER PCB FREEZE".

---

# FINAL BATTERY

**2× LiFePO4 18650 3.2 V 3200 mAh in parallel = 6400 mAh / 20.5 Wh**, with PCM (2.5 V UVP) + 3 A PTC.

- **Evidence:** `BOM_FINAL.md` rows 6–8; `06_battery_life.md` §1–3 (derated ≈153 days / nominal ≈200 days zero-solar at 32 mAh/day); chemistry window 2.8–3.4 V from `power_manager.cpp:58-71` **[VERIFIED]**.
- **Rationale:** the two-cell pack converts a zero-solar endurance coin-flip into margin (`06_battery_life.md` §8); LiFePO4 has no thermal-runaway failure mode for a sealed 50–60 °C box; 6400 mAh matches the sim battery model (`NODE_BATTERY_MAH=6400`).
- **Risk:** the 32 mAh/day load it is sized against is **[ESTIMATED, not measured]** (see `docs/POWER_BUDGET_REVIEW.md`). Cells are paralleled — brand/grade match required.
- **Procurement impact:** **safe to purchase now** (branded cells, e.g. EVE/Lishen); needed for bench sleep-current measurement.

---

# FINAL SOLAR PANEL

**6 V / 2 W PET marine laminate**, bracket-mounted, shaded deck placement.

- **Evidence:** `BOM_FINAL.md` row 11; `06_battery_life.md` §4 (monsoon 25× load nominal, 30-day overcast safe); `BUOYANCY_SURVIVAL_ANALYSIS.md` (0.4 kg).
- **Rationale:** 6 V clears the CN3152's 4.4–6 V input window at partial shading; PET marine laminate survives humidity/vibration vs rigid mono panels (V0 C5); 2 W on open water is 15–40× the daily load even in cloud **[ESTIMATED — G14 soak pending]**.
- **Risk:** harvest estimate unmeasured; wiring polarity and the SS34 blocking diode must be verified (G5/G14).
- **Procurement impact:** **safe to purchase now**.

---

# FINAL CHARGE CONTROLLER

**CN3152 LiFePO4 solar charger** (3.65 V termination), one per node.

- **Evidence:** `BOM_FINAL.md` row 10; `04_power_architecture.md`; `architecture.md` §2.3; V0 `README_V0.md` diagram.
- **Rationale:** the only repo-named charger tuned for LiFePO4 3.65 V termination; CN3152 modules are India-accessible; a generic TP4056 (Li-ion 4.2 V) would overcharge the 3.2 V cell — rejected.
- **Risk:** module quality varies; verify termination voltage on the bench before field use (G5 charging test).
- **Procurement impact:** **safe to purchase now**.

---

## Freeze-adjacent selections (single, locked, carry the same freeze)

- **Boost:** TPS61023 3.3 V PFM (`BOM_FINAL` row 9) — the only documented topology that keeps sleep in the tens-of-µA (`04_power_architecture.md`).
- **VEXT gate:** DMG2305 + 2N7002 (row 12) — firmware-driven (`power_manager.cpp:18-22`); polarity is the G5 bench item.
- **ADC dividers:** battery 1:1 (FSR 6.2 V), solar 2:1 (FSR 9.3 V) — firmware-locked, never substitute the ratio.
- **Antenna:** SMA 865–868 MHz 3 dBi whip (row 4) — matches the E22-900M30S SMA and the MESH_PROTOCOL band.

---

## Freeze verdict at the component level

All **architecture-level selections have converged to exactly one part each** (C1 LoRa variant is resolved here). What prevents a full **HARDWARE DESIGN FREEZE** is not selection ambiguity — it is the remaining two P1 gates: **PCB design package [MISSING]** and **HIL validation [MISSING]**. (G16/G17 sensor drivers were the third gate and were **resolved in code 2026-08-17** — see `docs/BLOCKER_STATUS_MATRIX.md` P1-1.) See `docs/HARDWARE_FREEZE_DECISION.md`.
