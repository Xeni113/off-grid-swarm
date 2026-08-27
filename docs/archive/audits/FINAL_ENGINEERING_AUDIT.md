# FINAL ENGINEERING AUDIT

**Date:** 2026-08-15
**Scope:** Every generated document, firmware change, BOM, and simulation asset in the Off-Grid Swarm repository (scratch workspace).
> **HISTORICAL SNAPSHOT** — numbers herein reflect 2026-08-15 (sim suite "28 asserts"). Current: sim **127/127**, native **27/27**, ESP32 build SUCCESS — see `docs/BLOCKER_STATUS_MATRIX.md` / `TEST_RESULTS.md`.
**Method:** Cross-checked firmware (`firmware/`) against hardware docs (`docs/hardware/`, `hardware/`), integration guides (`docs/HARDWARE_INTEGRATION_GUIDE.md`), simulation (`simulation/`), and all audit/report docs. Ran the verification gates to confirm the code state before auditing.

**Verification gates re-run during this audit:**

| Gate | Result |
|---|---|
| Native suite (`test\run_native_msvc.bat`) | **PASS — 20 tests, 0 failures** |
| ESP32-S3 build | **PASS** (verified earlier this session) |
| Simulation suite (`python test_simulator.py`) | **PASS — 28 asserts** (verified earlier this session) |

---

## 1. Executive summary

The repository is **structurally consistent on its core truths** — pin map, I2C addresses, Vext polarity, energy cadence, fault-flag semantics — but contains **one P0 procurement hazard, four P1 integration contradictions, and a cluster of P2 stale/duplicated documents** created when newer phases (V1 hardware package, asset-protection phase) superseded older ones without retiring them.

Two issues found in this audit were **errors introduced by the audit author's own earlier edits** and are corrected in this pass (see §2.1, §2.2).

---

## 2. Contradictions found

### 2.1 [FIXED] Solar ADC divider ratio — `docs/hardware/03_pcb_block_diagram.md` (§2, §3)

**Contradiction:** The PCB block diagram specified the panel divider as **1 MΩ/1 MΩ (1:1)** and battery as 1 MΩ/1 MΩ. Firmware (`power_manager.h`) computes the solar channel with **FSR 9.3 V → 2:1 ratio** (`9.3f / 4095.0f`), and `HARDWARE_INTEGRATION_GUIDE.md` §1.3 documents **200 kΩ/100 kΩ**. A 1:1 solar divider clips at 6.2 V — a cold panel reaches ~7.2 V Voc, saturating the ADC and breaking `isCharging()` logic.

**Action taken:** Corrected `03_pcb_block_diagram.md` to 2 MΩ/1 MΩ (2:1, FSR 9.3 V) for the panel; battery 1:1 (FSR 6.2 V) unchanged. Also corrected the ADC channel labels (GPIO1 = ADC1_CH0, GPIO2 = ADC1_CH1 on ESP32-S3) in both `03_pcb_block_diagram.md` and `PIN_MAPPING.md`.

**Impact:** PCB fab can now be laid out with the correct divider. **Do not fabricate from the old text.**

### 2.2 [FIXED] ADC channel labels — `docs/hardware/PIN_MAPPING.md` (§1, §3)

**Contradiction:** Battery ADC labeled `ADC1_CH2` on GPIO2; solar `ADC1_CH1` on GPIO1. ESP32-S3 maps **GPIO1 → ADC1_CH0, GPIO2 → ADC1_CH1**. Corrected in `PIN_MAPPING.md` §1/§3 and `03_pcb_block_diagram.md` §3.

---

### 2.3 [OPEN — P1] Firmware default frequency 915.0 MHz vs V1 865–867 MHz band

**Where:** `firmware/src/config_manager.cpp:9` (`_config.loraFrequency = 915.0f;`) · `firmware/test/test_native.cpp:95,245` (asserts 915.0) · `docs/HARDWARE_INTEGRATION_GUIDE.md` §2 step 6 (documents 915 as the default) · `docs/hardware/02_bill_of_materials.md` #3/#4 (865–868 MHz module + antenna) · `docs/FIRMWARE_ARCHITECTURE.md` (865.5 MHz "normative V1 design")

**Contradiction:** The entire V1 package specifies the **865–867 MHz India SRD band** (module, antenna, field-trial guide `FREQ=865.5`), but a node that boots **without provisioning transmits at 915.0 MHz** — out of band in India and mismatched with the 865–868 MHz antenna (poor VSWR, possible PA stress).

**Fix:** Change the default to `865.5f` in `config_manager.cpp`, update the two test assertions, and update HIG §2 step 6. One-line change + test edits.

### 2.4 [OPEN — P1] GPS: firmware has a driver; HIG says it does not — `docs/HARDWARE_INTEGRATION_GUIDE.md` §4

**Contradiction:** HIG §4 states *"GPS is not a V1 component — the firmware has no GPS driver … Do not add GPS hardware or code in this milestone."* The asset-protection phase **added** `firmware/src/asset_protection/gps_interface.{h,cpp}`, `nmea_parser`, `geofence_manager` consuming GPS fixes, HAL pins 47/48, and `BOM_FINAL.md` §4 lists the GPS add-on kit. `ENGINEERING_MATURITY_REPORT.md` §3.8 (GPS "no hardware or driver") is likewise stale.

**Fix:** Rewrite HIG §4 to state GPS is an optional V1.1 add-on gated behind hardware presence, pointing at `BOM_FINAL.md` §4 and the geofence docs. Update the maturity report GPS row.

### 2.5 [OPEN — P1] Power threshold table vs firmware — `docs/POWER_MANAGEMENT.md` §3

**Contradiction:** The doc's state table and `firmware/src/power_manager.h` disagree on exits:

| State | Doc enter/exit | Firmware enter/exit | Match? |
|---|---|---|---|
| HEALTHY | ≥ 3.25 / **< 3.20** | ≥ 3.25 / **< 3.25** (fast drop < 3.10 → CRITICAL) | ✗ |
| CONSERVE | 3.10–3.25 / **≥ 3.15** | 3.10–3.25 / **≥ 3.25** | ✗ |
| CRITICAL | < 3.10 / ≥ 3.15 | < 3.10 / ≥ 3.15 | ✓ |
| BROWNOUT_GUARD | < 3.00 / ≥ 3.10 | < 3.00 / ≥ 3.10 | ✓ |

Additionally `ENERGY_CONSERVE_EXIT_V = 3.15` in `power_manager.h` is **dead** — never referenced in `classifyEnergyWithHysteresis()` (CONSERVE exits at ≥ `ENERGY_HEALTHY_V`). The doc also promises behavior the firmware does not implement: "10-minute moving solar trend may relax CONSERVE" and "OTA only when solar is present" (V1 has **no OTA** — `02_bill_of_materials.md` #1).

**Fix:** Align the doc table to firmware (or fix firmware if the doc is authoritative — the unit tests encode the firmware behavior). Remove the dead constant. Mark the solar-trend-relax and OTA rows as "V2 aspiration, not implemented."

---

## 3. Duplicated / stale information

### 3.1 [P0] Two BOMs — `hardware/archive/bill_of_materials_V0.md` (V0) vs `docs/hardware/02_bill_of_materials.md` + `BOM_FINAL.md` (V1)

The repo root still carries the **V0 BOM**: single 3200 mAh cell, **915 MHz antenna**, DevKitC-1 as the node MCU, 2 glands, **no TPS61023 boost, no PCM, no MS5837 probe, no BME280, no Gore vent**, ≈ $33.75. The V1 package (`docs/hardware/README.md`) says it "supersedes the V0 documentation in `hardware/`" — but the V0 files are still the first thing a new engineer reads, and no deprecation notice exists in them.

**Fix (P0):** Either delete `hardware/archive/bill_of_materials_V0.md` / `hardware/archive/README_V0.md`, or prepend a prominent banner: *"SUPERSEDED — use `docs/hardware/BOM_FINAL.md` and `docs/hardware/` for any purchase or build."*

### 3.2 [P2] Duplicate pin tables across five documents

Pins are specified in: `docs/architecture.md`, `hardware/archive/README_V0.md`, `docs/HARDWARE_INTEGRATION_GUIDE.md` §1, `docs/hardware/03_pcb_block_diagram.md` §3, `docs/hardware/PIN_MAPPING.md`. **All five now agree on the core map** (SPI 8–14, I2C 4/5, ultrasonic 6/7, ADC 1/2, Vext 15) — verified in this audit. The risk is drift: `PIN_MAPPING.md` declares itself authoritative and should be the single maintained table; the others should reference it rather than restate.

### 3.3 [P2] `docs/architecture.md` is V0

States *"multi-year lifespans from a single 3200mAh 18650 cell"* and *"100 kΩ/100 kΩ divider"* — both superseded by V1 (2× 3200 mAh, 6-month target; 1 MΩ-class dividers). Same file is cited as a companion in HIG §1. Needs a superseded banner pointing to `docs/V1_HARDWARE_ARCHITECTURE.md` + `docs/hardware/`.

### 3.4 [P2] `docs/hardware/README.md` — stale index and endurance number

- Document map lists only 01–14; the 8 new integration files (`BOM_FINAL`, `PIN_MAPPING`, `WIRING_DIAGRAMS`, `PROCUREMENT_GUIDE`, `ASSEMBLY_GUIDE`, `SENSOR_CALIBRATION_GUIDE`, `FIRST_POWER_ON_CHECKLIST`, `FIRST_FIELD_TEST_CHECKLIST`) are missing from the index.
- Key-numbers table: *"Zero-solar reserve ≈ 175–200 days"* vs `06_battery_life.md`'s **≈ 153 days derated / 200 nominal**. 175 appears nowhere in the sizing math — internal inconsistency.

### 3.5 [P2] `docs/TEST_COVERAGE_REPORT.md` — stale native-suite count

Reports the native suite as **10 tests**. Current suite: **20** (asset-protection additions landed after the report was written). The "blocked, use MSVC runner" note is accurate and should stay.

### 3.6 [P3] Historical audit documents

`docs/HARDWARE_SOFTWARE_GAP_ANALYSIS.md`, `docs/REPOSITORY_TRUTH_REPORT.md`, `docs/roadmap.md` describe states that no longer hold (e.g., "no serial provisioning exists" — provisioning was implemented; "BOM specifies a 915 MHz antenna" — superseded). These are dated artifacts; they should carry a "snapshot at <date>" banner rather than be silently treated as current.

---

## 4. Simulation ↔ firmware mismatches

| # | Item | Simulation | Firmware | Severity |
|---|---|---|---|---|
| 4.1 | **Hop budget** | `MAX_HOPS = 5` (`mesh_simulator.py:17`) | `MESH_MAX_HOPS = 8` (`packet_manager.h:27`), MESH_PROTOCOL hop_limit 1..8 | **P2** — sustained scenario cannot reproduce an 8-hop chain |
| 4.2 | **Sleep current** | `SLEEP_COST_MAH_PER_MIN = 0.00025` = **15 µA** | HIG target **≤ 30 µA** ("15 µA repo figure is a target, not an acceptance result") | **P2** — sim endurance is 2× optimistic on sleep alone |
| 4.3 | **Battery model** | Linear mAh drain; `battery_pct = mAh / 6400` | Voltage-curve % (`getBatteryPercentage()`: 3.4→100 … 2.8→0), 4-level energy classification | **P2** — sim cannot model CONSERVE/CRITICAL cadence changes |
| 4.4 | **Solar harvest** | No solar input in the sim energy model | Hardware budget includes 8–37× harvest margin | **P3** — sim is a pessimistic lower bound; document this |
| 4.5 | **Packet schema** | `Packet(origin, sender, seq, hops, water, battery_pct, alarm)` | `MeshPacket` JSON (seq, hops, telemetry: waterLevelMm, batteryPercentage, timestamp, faultFlags, solarMv, tamperFlags, geoZone) | **P3** — accepted abstraction (sim is a model, not a codec twin); note the `alarm` bool has no firmware equivalent (alarm = cadence switch) |

**Net:** the sim is directionally correct but **cannot validate** hop-budget limits, energy-state duty cycling, or fault-flag telemetry. For pre-river validation, 4.1–4.3 should be aligned (cheap: change three constants + a cadence model).

---

## 5. Mismatched power assumptions (beyond §2.5)

| # | Item | Value A | Value B | Verdict |
|---|---|---|---|---|
| 5.1 | ADC divider values | HIG §1.3: battery **100 k/100 k**, solar **200 k/100 k** | BOM #13: "**1 MΩ** divider set" | **P2** — ratio is what matters and both are correct (1:1 / 2:1); unify docs on the 1 MΩ-class set (10× less sleep leakage) |
| 5.2 | TX current | HIG Stage 4: "~120 mA transient" | Sim `TX_COST_MAH = 0.0067` = 120 mA × 0.2 s | ✓ consistent |
| 5.3 | Endurance claim | `06_battery_life.md`: 153 derated days | `docs/hardware/README.md`: "175–200 days" | **P2** — 153 < 180 (6-month mandate): the "battery alone meets 6 months" claim holds **only with solar**; fix the README number and make the caveat explicit |
| 5.4 | Sleep budget | `04_power_architecture.md`: ≤ 30 µA | `06_battery_life.md` total 32 mAh/day | ✓ consistent |

---

## 6. Verified consistent (not issues — audit confirmation)

- **Pin map** — all five pin documents agree post-fix (SPI 8/9/10/11/12/13/14, I2C 4/5, ultrasonic 6/7, ADC 1/2, Vext 15).
- **I2C addresses** — 0x68 MPU6050 · 0x76 MS5837 · 0x77 BME280 (SDO→3V3) consistent across `03_pcb_block_diagram.md`, `PIN_MAPPING.md`, `BOM_FINAL.md`, `WIRING_DIAGRAMS.md`.
- **Vext polarity** — HIGH=ON (G6) everywhere: `hardware/archive/README_V0.md`, HIG, `04_power_architecture.md`, `PIN_MAPPING.md`, `WIRING_DIAGRAMS.md`.
- **Fault-flag semantics** — 0x01 ultrasonic / 0x02 IMU in `packet_manager.h` matches HIG Stage 3 and `TEST_RESULTS.md`.
- **Energy cadence** — 5 min (HEALTHY) / 30 s (alarm) / 15 min (CONSERVE) / 1 h (CRITICAL) matches between `telemetry_manager.cpp` and `POWER_MANAGEMENT.md`.
- **Battery curve** — 2.8 V (0%)–3.4 V (100%) consistent between firmware and `06_battery_life.md`.
- **Provisioning command set** — HIG list matches `telemetry_manager.cpp` implementation (NODE/FREQ/TX/ALARM/THRESH/PWR/SF/SIM/SAVE/STATUS/RESET + SET GEOFENCE + BEACON).
- **Cost math** — `BOM_FINAL.md` / `PROCUREMENT_GUIDE.md` roll-ups check out ($342 + $77 + $35 = $454; V1.1 +$30).

---

## 7. Change log (this audit)

| File | Change |
|---|---|
| `docs/hardware/PIN_MAPPING.md` | Fixed ADC channel labels (GPIO1=ADC1_CH0, GPIO2=ADC1_CH1) |
| `docs/hardware/03_pcb_block_diagram.md` | Panel divider → 2:1 (FSR 9.3 V); ADC channel labels; battery divider annotated 1:1 FSR 6.2 V |

**Intentionally NOT changed (per instruction to audit, not fix):** firmware 915 MHz default, HIG §4 GPS text, POWER_MANAGEMENT thresholds, stale V0 BOMs, sim constants, test-coverage count. Each is ranked with a precise fix in `CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md`.
