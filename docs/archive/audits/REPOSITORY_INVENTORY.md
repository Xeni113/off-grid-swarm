# REPOSITORY INVENTORY — Off-Grid Swarm "Buoy-Bots"

**Auditor:** Lead Systems Engineer / Independent Technical Auditor
**Date:** 2026-08-16 · **Updated:** 2026-08-17 (drivers G16/G17 landed, counts corrected — see `docs/BLOCKER_STATUS_MATRIX.md`)
**Method:** every entry below was located in the working tree and cross-checked (builds/tests re-run on 2026-08-16; git snapshot = single commit `cfbbd06` + uncommitted working-tree changes).
**Tags:** [VERIFIED] = evidence found in tree/run · [DOCUMENTED] = claims exist in docs only · [IMPLEMENTED] = code exists · [TESTED] = automated tests pass · [MISSING] = no evidence · [CONTRADICTION] = conflicting evidence.

---

## 1. Source Tree (top levels, excluding vendor/build noise)

```
off-grid-swarm/                         (git: 1 commit cfbbd06 "Initial snapshot"; 4,417 tracked files)
├── README.md                           [STALE] V0-era tree, references hardware/bill_of_materials.md (moved), no docs/hardware/, no asset_protection/
├── TEST_RESULTS.md                     [CORRECTED 2026-08-17] sim 127 asserts, native 27 tests, RAM 7.5%/Flash 13.8%
├── docs/                               (52 markdown files — see §4)
│   ├── architecture.md                 [V0, no superseded banner]
│   ├── MESH_PROTOCOL.md                [target-design V1 binary protocol — NOT implemented]
│   ├── V1_HARDWARE_ARCHITECTURE.md     [buoy design, PROPOSED]
│   ├── CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md   [prior audit 2026-08-15; several items since resolved, several open]
│   ├── SIMULATION_COMPARISON_REPORT.md [UNTRACKED in git; campaign harness "removed from tree"]
│   ├── STRESS_TEST_REPORT.md           [UNTRACKED in git; campaign harness "removed from tree"]
│   ├── SIMULATION_VALIDATION_REPORT.md [9-scenario campaign; scenario scripts not committed]
│   └── hardware/                       (15-file V1 deployment package: 01..14 + integration files)
├── simulation/
│   ├── mesh_simulator.py               [IMPLEMENTED][TESTED] discrete-event digital twin (flood + FADCR modes)
│   ├── fadcr.py                        [IMPLEMENTED][TESTED] ETX routing engine (sim; firmware port in firmware/src/fadcr_router.h)
│   ├── test_simulator.py               [TESTED] 127 asserts, all PASS (re-run 2026-08-16)
│   └── README.md                       [CORRECTED 2026-08-17] says "127 asserts"
├── firmware/
│   ├── platformio.ini                  [VERIFIED] esp32s3-devkitc-1 (arduino) + native env
│   ├── include/hal_interface.h         [VERIFIED] 19 pin constants (13 base + 6 V1.1 asset-protection)
│   ├── src/                            [IMPLEMENTED][BUILDS] main, config, power, sensor, packet, lora, telemetry, drivers/ (ms5837, bme280) + asset_protection/ (8 modules)
│   ├── test/                           [TESTED] test_native.cpp = 27 tests, 0 failures (re-run 2026-08-17 after G16/G17); mocks/; run_native_msvc.bat
│   └── .pio/build/esp32s3-devkitc-1/   [VERIFIED] firmware.bin built 2026-08-16, RAM 7.5%, Flash 13.6%
├── hardware/
│   ├── README.md                       [banner: superseded → docs/hardware/]
│   └── archive/                        V0 docs, both carry "ARCHIVED / Do not purchase" banners
├── research/
│   ├── README.md                       overview
│   └── protocol_evaluation.md          protocol trade-off study (flooding chosen)
├── field-tests/
│   ├── README.md                       test protocols (range/battery/hops)
│   └── test_log_template.md            template only — NO field results anywhere in repo
└── tests/README.md                     [STALE] says native suite = "10 tests" (actual 20)
```

**Repo hygiene notes:** the initial snapshot committed `.venv/` and `firmware/.pio/libdeps/` (machine-specific vendor trees, ~4,417 files); no `.gitignore` exists. Not an audit blocker, but a maintenance risk.

---

## 2. Major Components

| # | Component | Purpose | Implementation location | Status (evidence) |
|---|---|---|---|---|
| 1 | **Simulator (digital twin)** | Discrete-event mesh model: roles, loss, collisions, energy, drift, failure, gateway | `simulation/mesh_simulator.py` | [IMPLEMENTED][TESTED] 127 asserts PASS; determinism verified (seed 42 byte-identical across runs; seed-7 flood baseline matches hardcoded test values exactly) |
| 2 | **Routing — flood** | Broadcast flood + dedup (32-entry) + hop limit + CSMA backoff | `simulation/mesh_simulator.py`; `firmware/src/lora_manager.cpp` | [IMPLEMENTED][TESTED][DOCUMENTED] both layers; firmware hop limit hardcoded **5** |
| 3 | **Routing — FADCR** | ETX route learning, ROUTE_ADV, failover, route aging, flood fallback | `simulation/fadcr.py` + FADCR paths in `mesh_simulator.py`; **firmware port** `firmware/src/fadcr_router.h` + `lora_manager.cpp` | [IMPLEMENTED][TESTED][DOCUMENTED] both layers — **firmware port landed 2026-08-17** with simulator parity (152-op replay, `tests/fadcr_parity/`) |
| 4 | **Networking (PHY integration)** | RadioLib SX1262 SPI driver, JSON mesh frames, RX guard, sleep-before-deep-sleep | `firmware/src/lora_manager.cpp` | [IMPLEMENTED][BUILDS] compiled; **no HIL evidence**; radio sleep command wired (G10); no CAD/ACK |
| 5 | **Hardware** | V1 buoy design package: BOM, pin map, PCB block, power, solar, battery, enclosure, assembly, procurement | `docs/hardware/` (15 files) + `docs/V1_HARDWARE_ARCHITECTURE.md` + `docs/V1_FIELD_PROTOTYPE_HARDWARE.md` | [DOCUMENTED] complete and internally coherent; **no physical build evidence**; MS5837/BME280 drivers now implemented (G16/G17, 2026-08-17); carrier PCB design package = design inputs only (`hardware/pcb/`) |
| 6 | **Firmware** | ESP32-S3 node firmware: config, power, sensors (JSN-SR04T + MPU6050 + MS5837 + BME280), packet codec, telemetry state machine, asset protection | `firmware/src/` (8 top-level + drivers/ + 8 asset-protection files) | [IMPLEMENTED][TESTED][BUILDS] 27 native tests PASS; ESP32-S3 build SUCCESS (RAM 7.5%, Flash 13.8%); deep sleep wired; **no OTA code**; GPS driver ships (hardware optional) |
| 7 | **Documentation** | 52 files in `docs/` | see §4 | [DOCUMENTED] extensive but with **drift**: multiple stale counts (28/10 asserts), 915 MHz-era historical docs unmarked, "175–200 days" not derivable, MESH_PROTOCOL unimplemented |
| 8 | **Testing** | Firmware native (Unity) + sim asserts + build gates | `firmware/test/test_native.cpp`; `simulation/test_simulator.py` | [TESTED] 27/27 native; 127/127 sim; ESP32 build PASS — see `docs/TEST_COVERAGE_AUDIT.md` |
| 9 | **Deployment** | Field-trial guidance, checklists, gap roadmap (G1–G17), OTA strategy | `docs/FIELD_TRIAL_EXECUTION_GUIDE.md`, `docs/DEPLOYMENT_ROADMAP.md`, `docs/NEXT_30_DAYS_EXECUTION_PLAN.md`, `docs/OTA_UPDATE_STRATEGY.md` | [DOCUMENTED] plans only; **no field trial executed** (field-tests/ contains templates only); OTA is design-only |

---

## 3. What the tree does NOT contain (verified by glob + grep)

- No raw datasets, CSV outputs, seed files, or JSON result artifacts anywhere (`**/*.{csv,json,seed,dat,npz}` → 0 files; note: JSON sources exist under `.venv`, excluded as vendor).
- No simulation campaign scripts (only plan/report documents referencing them). — **SUPERSEDED 2026-08-16:** `simulation/campaigns.py` committed; raw outputs in `simulation/output/`.
- No PCB schematic/Gerber files (design-inputs package only: `hardware/pcb/` netlist + constraints; no EDA artifact).
- No field-trial results, no hardware bring-up logs (HIL evidence = 0).
- No OTA implementation in firmware (0 matches for OTA/esp_ota/Update).
- No FADCR implementation in firmware (0 matches) — **SUPERSEDED 2026-08-17:** firmware port landed (`firmware/src/fadcr_router.h`, wired through `lora_manager.cpp`) with simulator parity (`tests/fadcr_parity/`).
- No MS5837 / BME280 drivers in firmware (0 matches). — **SUPERSEDED 2026-08-17:** drivers in `firmware/src/drivers/` (G16/G17).

---

## 4. Documentation inventory (`docs/`, 52 files)

**Current-state core (V1):** `V1_HARDWARE_ARCHITECTURE.md`, `V1_FIELD_PROTOTYPE_HARDWARE.md`, `hardware/` package (01–14 + BOM_FINAL, PIN_MAPPING, WIRING_DIAGRAMS, ASSEMBLY_GUIDE, PROCUREMENT_GUIDE, SENSOR_CALIBRATION_GUIDE, FIRST_POWER_ON/FIELD_TEST checklists), `FIRMWARE_ARCHITECTURE.md`, `POWER_MANAGEMENT.md`, `NODE_STATE_MACHINE.md`, `MESH_PROTOCOL.md`, `HARDWARE_INTEGRATION_GUIDE.md`.

**Audits/reports (2026-08-15 era):** `REPOSITORY_TRUTH_REPORT`, `TARGET_ARCHITECTURE_AUDIT`, `HARDWARE_SOFTWARE_GAP_ANALYSIS`, `ENGINEERING_MATURITY_REPORT`, `FINAL_ENGINEERING_AUDIT`, `AUDIT_FINAL`, `P0_P1_RESOLUTION_REPORT`, `HARDWARE_GO_NO_GO_REPORT`, `FINAL_READINESS_REPORT`, `RELEASE_v1.0_FREEZE`, `SIMULATION_VALIDATION_REPORT`, `SIMULATION_COMPARISON_REPORT` (untracked), `STRESS_TEST_REPORT` (untracked), `CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE`.

**Plans:** `DEPLOYMENT_ROADMAP`, `NEXT_30_DAYS_EXECUTION_PLAN`, `RESEARCH_VALIDATION_PLAN`, `FADCR_FORWARDING_INTEGRATION_PLAN`, `ASSET_PROTECTION_TEST_PLAN`, `ASSET_PROTECTION_THREAT_MODEL`, `ANCHOR_AND_TETHER_DESIGN`, `BUOYANCY_SURVIVAL_ANALYSIS`, `SECURITY_GAP_REPORT`, `OTA_UPDATE_STRATEGY`, `FIELD_TRIAL_EXECUTION_GUIDE`, `FIRMWARE_ARCHITECTURE`, `TEST_COVERAGE_REPORT`, `FINAL_ENGINEERING_AUDIT`, `roadmap.md`, `architecture.md`.

**Status legend used in all audit deliverables:** [VERIFIED] [DOCUMENTED] [IMPLEMENTED] [TESTED] [PARTIALLY IMPLEMENTED] [MISSING] [CONTRADICTION] [UNVERIFIED CLAIM].
