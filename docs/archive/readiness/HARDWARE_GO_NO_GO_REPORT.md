# HARDWARE GO/NO-GO REPORT

**Date:** 2026-08-15 · **Mode:** VALIDATION — assessment only, no changes made.
**Inputs:** `AUDIT_FINAL.md` (consistency audit) · `SIMULATION_VALIDATION_REPORT.md` (campaign) · `docs/hardware/*` (15-file package + 8 integration files) · `BOM_FINAL.md` · `PROCUREMENT_GUIDE.md` · firmware HAL + power/telemetry implementation.
> **HISTORICAL SNAPSHOT** — reflects 2026-08-15 state; superseded by the 2026-08-16/17 audits (`REPRODUCIBILITY_AUDIT.md`, `HARDWARE_FREEZE_DECISION.md`, `BLOCKER_STATUS_MATRIX.md`).

---

## 1. Readiness assessment

### 1.1 Is the BOM frozen?

| Aspect | Status | Evidence |
|---|---|---|
| V1 base node BOM | **FROZEN** | `BOM_FINAL.md` Rev B0 — 28 lines, ≈ $85.50/node, every line mapped to supplier channel + verify-at gate; supersedes the archived V0 BOM (P0-1 resolved) |
| V1.1 add-on kit | **NOT FROZEN (optional)** | GPS / enclosure switch / LED / buzzer = +$7.50, marked "optional V1.1" in `BOM_FINAL.md` §4; firmware-ready, hardware not required for V1 |
| Open items that affect ordering | **None for base build** | Two flagged [UNKNOWN] items are bench-test items, not BOM items: JSN-SR04T echo level, I2C-over-10 m cable. They do not change the order list. |

**Verdict: BOM FROZEN for the V1 base node (ordering-ready).**

### 1.2 Is the pin mapping frozen?

| Aspect | Status | Evidence |
|---|---|---|
| 13 core pins | **FROZEN** | `PIN_MAPPING.md` Rev B0 = `hal_interface.h` exactly: SPI 8–14, I2C 4/5, ultrasonic 6/7, ADC 1/2 (CH0/CH1 — corrected 2026-08-15), Vext 15 (HIGH=ON). Consistent across HAL, wiring, PCB doc, HIG. |
| ADC divider ratios | **FROZEN** | Battery 1:1 (FSR 6.2 V), solar 2:1 (FSR 9.3 V) — firmware-locked constants; `03_pcb_block_diagram.md` corrected 2026-08-15 (was 1:1 for solar — would clip at 6.2 V). |
| V1.1 pins (16/18/21/47/48) | **NOT FROZEN (proposed)** | In HAL, gated by hardware presence; not in V1 BOM. |
| Residual risk | **One firmware gap** | ADC attenuation never set in `power_manager.cpp`; docs claim 11 dB (AUDIT_FINAL P2-2). Pin *assignment* is frozen; the *ADC configuration* must be verified/set at bench. |

**Verdict: PIN MAPPING FROZEN (with one bench-verification item: attenuation).**

### 1.3 Are power calculations complete?

| Aspect | Status | Evidence |
|---|---|---|
| Load model | **COMPLETE** | `04_power_architecture.md`: 32 mAh/day at 5-min cycle; sleep ≤ 30 µA target; per-cycle duty 98.3 % sleep / 1.7 % awake / 0.03 % TX |
| Solar sizing | **COMPLETE** | `05_solar_sizing.md`: 6 V / 2 W panel, 0.58 chain efficiency, 8–37× load margin |
| Battery life | **COMPLETE** | `06_battery_life.md`: 6400 mAh → 200 days nominal / 153 derated; 6-month mandate requires solar (caveat corrected 2026-08-15) |
| Charging | **COMPLETE** | `07_charging_architecture.md`: CN3152 LiFePO4, 3.65 V termination, 400 mA; CN3791 upgrade path |
| Protection | **COMPLETE** | `08_protection_circuitry.md`: 12-row fault matrix; layered cutoff (firmware 2.8 V → PCM 2.5 V → fuse) |
| **Unverified number** | **Sleep current** | 30 µA is a *target*, not a measurement — HIG Stage 2 calls for ammeter verification at bring-up. This is the single number the endurance claim rests on. |

**Verdict: POWER CALCULATIONS COMPLETE on paper; one physical measurement (sleep current) gates final sign-off — a bring-up item, not a design gap.**

### 1.4 Are sensor interfaces complete?

| Sensor | Interface | Status | Evidence |
|---|---|---|---|
| MS5837 probe | I2C 0x76, Vext, 10 m cable | **COMPLETE** | driver + fault semantics; calibration guide §5; [UNKNOWN] I2C-over-cable integrity → G5 bench test |
| JSN-SR04T ultrasonic | GPIO 6/7, Vext | **COMPLETE** | driver, G4 fault flags (never "dry" on failure); [UNKNOWN] echo voltage → level-shift decision at G5 |
| MPU6050 IMU | I2C 0x68, Vext | **COMPLETE** | driver, tilt alarm, movement analyzer |
| BME280 | I2C 0x77 (SDO→3V3), always-on | **COMPLETE** | baro reference for stage math, RH ingress alarm |
| GPS (V1.1 optional) | UART1 47/48 | **COMPLETE (optional)** | NMEA parser + gps_interface gated; geofence degrades to UNKNOWN without it |

**Verdict: SENSOR INTERFACES COMPLETE for V1; two flagged G5 bench tests remain (echo level, probe-cable I2C) — both cheap and both pre-deployment.**

### 1.5 Are assembly instructions sufficient?

| Artifact | Status |
|---|---|
| `WIRING_DIAGRAMS.md` (wire-for-wire, 7 subsystems) | COMPLETE |
| `ASSEMBLY_GUIDE.md` (4 stages, hour-budgeted: 6–8 h first node) | COMPLETE |
| `SENSOR_CALIBRATION_GUIDE.md` (ordered calibration w/ tolerances) | COMPLETE |
| `FIRST_POWER_ON_CHECKLIST.md` (6-section smoke test, exit criteria) | COMPLETE |
| `FIRST_FIELD_TEST_CHECKLIST.md` (validation-day, acceptance table) | COMPLETE |
| `PROCUREMENT_GUIDE.md` (2-wave ordering, receiving inspection) | COMPLETE |

**Verdict: ASSEMBLY INSTRUCTIONS SUFFICIENT — "hours, not weeks" precondition met** (bench rig first, receiving inspection, polarity verified once).

---

## 2. Gating findings from the audit + campaign

| # | Finding | Class | Impact on GO/NO-GO |
|---|---|---|---|
| 1 | ADC attenuation not set in firmware (P2-2) | bench-verifiable | Condition — verify/set at G5 |
| 2 | Sim: collision-bound multi-hop delivery; topology SPOF at BB04 (P2-4/5) | design input for field layout, not hardware | Condition — re-site trial layout |
| 3 | Sim flood current 0.5 vs 2.5 m/s design (P2-6) | planning parameter | Condition — confirm mooring assumption |
| 4 | Firmware readiness = Arduino prototype; ESP-IDF V1 port pending (P1-1) | scope clarification | Condition — bench validates prototype; mesh/security validation waits for port |
| 5 | Sleep current unmeasured (30 µA target) | bring-up measurement | Condition — first bench item |

None of the five is a *hardware* defect or a missing part. All are bench/planning items that do not block procurement.

---

## 3. Verdict

# ⚠️ **GO WITH CONDITIONS**

**Rationale:** The V1 base node is **buildable today** — BOM frozen, pin map frozen, power/solar/battery/charging calculations complete, sensor interfaces complete, assembly instructions sufficient, and the P0/P1 contradictions from the prior audit are resolved. Procurement per `PROCUREMENT_GUIDE.md` can proceed immediately.

**Conditions (must be satisfied before field deployment; none block procurement):**

1. **At bench (G5), before any endurance claim:** measure sleep current ≤ 30 µA (HIG Stage 2); set/verify ADC attenuation (AUDIT_FINAL P2-2); G5 bench tests for JSN echo level and I2C-over-10 m cable.
2. **Before river trial:** re-site the mesh layout to remove the BB04 single-point-of-failure (AUDIT_FINAL P2-5) and confirm the mooring/flood-current assumption (P2-6) — or accept the drift-loss consequence documented in the campaign.
3. **Before mesh/security validation:** complete the ESP-IDF V1 binary-protocol port (AUDIT_FINAL P1-1); the Arduino prototype is sufficient for sensor/power/radio-link bench validation only.
4. **V1.1 add-on kit (GPS/switch/LED/buzzer):** optional, NOT gated — order with the base kit if the asset-protection feature set is wanted in the first trial, else defer.

**Why not unconditional GO:** the unmeasured sleep current and the two [UNKNOWN] sensor bench items are exactly the class of surprise that invalidates a 6-month unattended deployment. **Why not NO-GO:** none of the open items is a design defect, a missing part, or an architecture change — every one is a measurement, a constant, or a deployment-planning input.

---

## 4. Post-procurement critical path (from `NEXT_30_DAYS_EXECUTION_PLAN.md`)

1. Procure (wave 1: PCB, SX1262, cells, panels) → receiving inspection per `PROCUREMENT_GUIDE.md` §4.
2. Bench rig → **sleep-current measurement + ADC attenuation** (unlocks endurance claim).
3. G5 sensor/radio/brownout checklists (`FIRST_POWER_ON_CHECKLIST.md`).
4. Local water trial + failure injection (`FIRST_FIELD_TEST_CHECKLIST.md`, `ASSET_PROTECTION_TEST_PLAN.md`).
5. Re-site trial mesh layout (condition 2), then river trial.
