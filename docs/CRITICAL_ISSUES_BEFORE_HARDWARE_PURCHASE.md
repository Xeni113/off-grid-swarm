# CRITICAL ISSUES BEFORE HARDWARE PURCHASE

**Date:** 2026-08-15 · **Source:** `FINAL_ENGINEERING_AUDIT.md` (full evidence)
**Severity definitions:** **P0** = must fix before buying hardware · **P1** = must fix before bench testing · **P2** = must fix before river testing · **P3** = future improvement.

---

## P0 — Must fix before buying hardware

### P0-1 · Superseded V0 BOM still in repo root

**Files:** `hardware/archive/bill_of_materials_V0.md`, `hardware/archive/README_V0.md`
**Risk:** A purchaser or assembler following the root files builds the wrong node: single 3200 mAh cell, **915 MHz antenna**, DevKitC-1 as the field MCU, no boost regulator, no PCM, no pressure probe, no BME280, no pressure vent — ≈ $33.75 vs the V1 ≈ $85.50 node. This is the exact "mismatched BOM entry" class that defeats a purchase.
**Fix (pick one):**
1. **Delete** both files (the V1 package in `docs/hardware/` fully supersedes them), or
2. Prepend a banner to each: *"SUPERSEDED — use `docs/hardware/BOM_FINAL.md` (ordering) and `docs/hardware/` (design) for any purchase or build."*
**Acceptance:** a first-time reader of `hardware/` cannot be misled into ordering V0 parts. Recommended: option 2 if `hardware/archive/README_V0.md`'s Vext circuit is still referenced as the G6 polarity reference; option 1 otherwise.

---

## P1 — Must fix before bench testing

### P1-1 · Firmware default frequency is 915.0 MHz — V1 band is 865–867 MHz

**Files:** `firmware/src/config_manager.cpp:9` · `firmware/test/test_native.cpp:95,245` · `docs/HARDWARE_INTEGRATION_GUIDE.md` §2 step 6
**Risk:** A node that boots un-provisioned transmits at 915 MHz — **out of the India SRD band** and **into a mismatched 865–868 MHz antenna** (poor VSWR, possible PA stress). Bench radio validation would fail confusingly before anyone remembers to set `FREQ=865.5`.
**Fix:** `_config.loraFrequency = 865.5f;` + update the two test assertions + HIG step 6 text. (One-line code change + tests; re-run `run_native_msvc.bat` + ESP32 build.)
**Acceptance:** fresh-boot node reports 865.5 MHz in `STATUS`; native tests green.

### P1-2 · HIG says "no GPS driver" — the driver now exists

**File:** `docs/HARDWARE_INTEGRATION_GUIDE.md` §4 (+ `docs/ENGINEERING_MATURITY_REPORT.md` §3.8 row)
**Risk:** Bench testers following HIG §4 ("Do not add GPS hardware or code") will skip wiring the GPS that `BOM_FINAL.md` §4 lists and that `geofence_manager`/`node_recovery_database` can consume. The guide contradicts the shipped firmware.
**Fix:** Rewrite HIG §4: GPS is an optional V1.1 add-on (pins 47/48, UART1, 9600 NMEA), gated by hardware presence; geofence reports UNKNOWN without it; point to `BOM_FINAL.md` §4 and `SENSOR_CALIBRATION_GUIDE.md`. Update the maturity-report GPS row to "driver shipped, hardware optional."
**Acceptance:** no document says the firmware lacks a GPS driver.

### P1-3 · Power threshold table contradicts firmware

**File:** `docs/POWER_MANAGEMENT.md` §3 vs `firmware/src/power_manager.h`
**Risk:** Bench staging of energy states (Stage 5: "stage battery to 3.0/2.9 V and verify CRITICAL/BROWNOUT_GUARD") will be validated against a doc whose HEALTHY/CONSERVE **exit** thresholds differ from the code (doc <3.20 / ≥3.15; code <3.25 / ≥3.25). Tests encode the code; the doc must follow.
**Fix:** Align the doc table to firmware; delete the dead `ENERGY_CONSERVE_EXIT_V = 3.15` constant; mark "solar-trend relax CONSERVE" and "OTA when solar" as **not implemented in V1** (V1 has no OTA).
**Acceptance:** doc table matches `classifyEnergyWithHysteresis()` exactly; no undefined constants remain.

---

## P2 — Must fix before river testing

### P2-1 · Simulation ↔ firmware: hop budget and energy model

**Files:** `simulation/mesh_simulator.py:17,25` (`MAX_HOPS=5`, sleep 15 µA) vs `firmware/src/packet_manager.h:27` (`MESH_MAX_HOPS=8`) and `docs/HARDWARE_INTEGRATION_GUIDE.md` (≤ 30 µA target)
**Fix:** `MAX_HOPS = 8`; `SLEEP_COST_MAH_PER_MIN` to the measured bring-up value (0.00025 → 0.0005 if 30 µA confirmed). Optionally model CONSERVE/CRITICAL cadence so sim battery-depletion tracks firmware energy states.
**Acceptance:** sustained scenario reproduces an 8-hop chain; sim endurance bound ≤ hardware derated number (153 days) when solar=0.

### P2-2 · Endurance number inconsistency

**Files:** `docs/hardware/README.md` ("zero-solar reserve ≈ 175–200 days") vs `docs/hardware/06_battery_life.md` (≈ 153 derated / 200 nominal)
**Risk:** 175 is not derivable from the sizing math; 153 < 180 means the "6 months on battery alone" claim holds **only with solar harvest**. Misquoted endurance could cause an undersized procurement.
**Fix:** Set README to "≈ 153 days derated / ≈ 200 nominal"; add the explicit caveat that the 6-month mandate requires the solar chain.

### P2-3 · `docs/hardware/README.md` document map missing the 8 integration files

**Fix:** Append `BOM_FINAL`, `PIN_MAPPING`, `WIRING_DIAGRAMS`, `PROCUREMENT_GUIDE`, `ASSEMBLY_GUIDE`, `SENSOR_CALIBRATION_GUIDE`, `FIRST_POWER_ON_CHECKLIST`, `FIRST_FIELD_TEST_CHECKLIST` to the map (each with one-line deliverable).

### P2-4 · `docs/TEST_COVERAGE_REPORT.md` native count is stale (10 → 20)

**Fix:** Update the native-suite section to 20 tests and add the asset-protection test rows (NMEA, geofence, tamper, movement, beacon, battery-recovery, neighbor DB, command codec).

### P2-5 · `docs/architecture.md` is V0 and contradicts V1 numbers

**Fix:** Add a superseded banner → `docs/V1_HARDWARE_ARCHITECTURE.md` + `docs/hardware/`; or update the battery/divider/lifespan lines. Also fix `docs/DEPLOYMENT_ROADMAP.md` G12 row (band decision is **made**: 865–867 MHz; not an open 0.5–1 d decision).

### P2-6 · ADC divider documentation unified on the 1 MΩ-class set

**Files:** `docs/HARDWARE_INTEGRATION_GUIDE.md` §1.3 (100 k/200 k) vs `02_bill_of_materials.md` #13 (1 MΩ set)
**Fix:** HIG text: "battery 1 MΩ/1 MΩ (1:1, FSR 6.2 V), solar 2 MΩ/1 MΩ (2:1, FSR 9.3 V) — 100 k-class equivalents acceptable at bench, 1 MΩ-class preferred for sleep leakage." Ratios are firmware-locked; values are a leakage trade.

---

## P3 — Future improvements

- **P3-1** · Historical audit docs (`HARDWARE_SOFTWARE_GAP_ANALYSIS.md`, `REPOSITORY_TRUTH_REPORT.md`, `roadmap.md`) get "snapshot at <date>" banners so their stale claims ("no provisioning exists", "915 MHz antenna in BOM") are not read as current.
- **P3-2** · Sim solar-input model (harvest margin) so the digital twin can test charge/consume cycles, not just drain.
- **P3-3** · Sim packet schema parity note (alarm bool vs firmware cadence-switch) documented in `simulation/README.md`.
- **P3-4** · Consolidate the five pin tables → single authoritative table in `PIN_MAPPING.md`; others reference it.

---

## Enforcement order (recommended)

1. **Before purchase:** P0-1 (retire V0 BOM) → then order per `BOM_FINAL.md`/`PROCUREMENT_GUIDE.md`.
2. **Before bench:** P1-1 (freq default) → P1-2 (GPS docs) → P1-3 (thresholds) → bench per `FIRST_POWER_ON_CHECKLIST.md`.
3. **Before river:** P2-1 → P2-2 → P2-3 → P2-4 → P2-5 → P2-6 → then `FIRST_FIELD_TEST_CHECKLIST.md`.
4. **Ongoing:** P3 items opportunistically.

**Estimate:** P0+P1 ≈ 2–3 h total (one code change + three doc edits). P2 ≈ 3–4 h. None of the fixes require new features — they are alignment of existing artifacts.
