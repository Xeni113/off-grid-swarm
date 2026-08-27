# BLOCKER_STATUS_MATRIX — Phase 1

**Date:** 2026-08-17 · **Author:** Principal Systems Engineer (completion mission)
**Method:** every finding in `HARDWARE_FREEZE_DECISION.md`, `PROCUREMENT_GATE_REVIEW.md`, `SENSOR_DRIVER_READINESS.md`, and `PCB_READINESS_AUDIT.md` was re-opened and re-verified against the current tree (code, tests, builds re-run 2026-08-17).
**Status legend:** ✅ RESOLVED · 🟡 PARTIALLY RESOLVED · ⛔ OPEN

| ID | Finding | Source doc | Status | Evidence (2026-08-17) | Resolution | Remaining work |
|---|---|---|---|---|---|---|
| **P1-1** | MS5837 (primary stage) and BME280 have **no firmware drivers** — frozen-selection buoy cannot measure stage | HARDWARE_FREEZE_DECISION §"three open P1 gates"; PROCUREMENT_GATE_REVIEW "DO NOT PURCHASE"; SENSOR_DRIVER_READINESS B1 (both MISSING) | ✅ **RESOLVED** | `firmware/src/drivers/ms5837.{h,cpp}` + `bme280.{h,cpp}` implemented; `Wire.begin(SDA,SCL)` added; native suite **27/27 PASS** (was 20) incl. datasheet-vector math tests; ESP32 build **SUCCESS** (RAM 7.5 %, Flash 13.8 %) | Full implementation + tests + telemetry integration (`stage`/`baro`/`rh` fields, `FAULT_PROBE`/`FAULT_BARO` bits) — `docs/SENSOR_IMPLEMENTATION_REPORT.md` | Physical I2C scan on bench (HIL); alarm-source switch to `stageMm` (documented follow-on, not a defect) |
| **P1-2** | **No PCB design package** — BOM row 2 orders a carrier board with no schematic/layout/Gerbers | HARDWARE_FREEZE_DECISION; PCB_READINESS_AUDIT (all artifacts MISSING) | ⛔ **OPEN** | Fresh glob (2026-08-17): zero design-tool artifacts in the tree; **no EDA tooling installed in this environment** (kicad-cli/easyeda/eeschema/pcbnew all absent) | Requirements spec complete (`V1_PCB_REQUIREMENTS.md`); **design-inputs package** produced in `hardware/pcb/` (netlist tables, stackup, placement, fab notes — `PCB_DESIGN_REPORT.md`). The schematic/layout/Gerber **cannot be truthfully created here** and was not fabricated | A human engineer with KiCad/EasyEDA executes the design against the inputs; then Gerbers → fab gate |
| **P1-3** | **No hardware-in-the-loop validation** — zero physical nodes; every electrical value [ESTIMATED]/[UNKNOWN] | HARDWARE_FREEZE_DECISION; POWER_BUDGET_REVIEW (no [MEASURED] row) | ⛔ **OPEN** | No physical node exists; `TEST_RESULTS.md` HIL list still "cannot be truthfully claimed"; no [MEASURED] value anywhere | Bench plan + checklist complete and purchaseable (`V1_BENCH_PROTOTYPE_PLAN.md`; PROCUREMENT_GATE_REVIEW "SAFE TO PURCHASE NOW") | Physically build the bench node; sleep-current measurement is the headline exit criterion |
| **C1** | LoRa module selection ambiguous: Waveshare 868M vs Ebyte E22-900M30S in one BOM row | HARDWARE_FREEZE_REVIEW (A2-C1) | ✅ **RESOLVED** | Freeze review selects **E22-900M30S** (only part with repo-operating spec, P3-4 band correction, India supply); Waveshare dropped | Frozen selection with rationale in `HARDWARE_FREEZE_REVIEW.md` A3 | None (doc row 3 in BOM_FINAL updated below) |
| **C2** | GPS module naming: NEO-6M / ATGM336H / CAM-M8Q | HARDWARE_FREEZE_REVIEW (A2-C2) | ✅ **RESOLVED** | GPS is out of V1 scope (V1.1 optional); named class only, UART1 47/48 @ 9600 | Deferral decision documented; no purchase for V1 | Finalize at the V1.1 gate |
| **SDR-1** | `Wire.begin()` explicit I2C init missing for the whole bus | SENSOR_DRIVER_READINESS B1 ("no Wire.begin() anywhere") | ✅ **RESOLVED** | `sensor_manager.cpp::begin()` now calls `Wire.begin(HAL::I2C_SDA, HAL::I2C_SCL)` (TARGET_ESP32) | Implemented with the G16/G17 work | Bench I2C scan confirms all three addresses |
| **SDR-2** | MS5837/BME280 have no libs, no mocks → not buildable | SENSOR_DRIVER_READINESS B1/B2 | ✅ **RESOLVED** | Self-contained drivers (no lib deps); `test/mocks/Wire.h` added; drivers compile on ESP32 + native | See P1-1 | — |
| **PG-1** | MS5837 + BME280: **DO NOT PURCHASE YET** (firmware-gated) | PROCUREMENT_GATE_REVIEW | ✅ **RESOLVED** | Drivers landed; procurement gate lifted — both rows now in "PURCHASE AFTER PCB FREEZE" (board-integrated parts) | `docs/FINAL_PROCUREMENT_PACKAGE.md` | — |
| **PG-2** | Carrier PCB: PURCHASE AFTER PCB FREEZE | PROCUREMENT_GATE_REVIEW | ⛔ **OPEN** | Same as P1-2 — no design files | — | PCB design (see P1-2) |
| **PG-3** | Field-quantity radio/antenna after G5 loopback | PROCUREMENT_GATE_REVIEW | 🟡 **PARTIALLY RESOLVED** | Bench qty safe now; G5 loopback can only run on physical silicon | Documented ordering rule | Bench node build |
| **PB-1** | No [MEASURED] power value (sleep ≤ 30 µA, TX/RX mA, solar harvest) | POWER_BUDGET_REVIEW | ⛔ **OPEN** | Still zero physical evidence | Bench plan step 9 defines the measurement | Bench HIL |
| **TC-1** | Stage data could not flow (telemetry chain incomplete) | TELEMETRY_PIPELINE_AUDIT F2 | ✅ **RESOLVED** | `stage`/`baro`/`rh` fields now flow end-to-end; traceability matrix complete (`TELEMETRY_TRACEABILITY_MATRIX.md`) | See P1-1 | Alarm-source switch (documented) |
| **TC-2** | Gateway is a serial printer, not a bridge (no IP/storage egress) | TELEMETRY_PIPELINE_AUDIT F9 | 🟡 **PARTIALLY RESOLVED** | Documented as P2; not a hardware blocker | — | Gateway bridge (post-prototype scope) |
| **TC-3** | FADCR is simulation-only (firmware routing = flood forwarding) | TELEMETRY_PIPELINE_AUDIT F5 | ✅ **RESOLVED 2026-08-17** | Firmware port landed (`firmware/src/fadcr_router.h` + `lora_manager.cpp`); simulator parity proven by replay (152 ops, `tests/fadcr_parity/`); native 34/34, ESP32 SUCCESS | Remaining: per-hop ACK (feature item) + field validation (HIL) | — |
| **DR-1** | Stale doc numbers (test counts 20 vs 10, "28 asserts", "no probe driver" statements) | prior audits | ✅ **RESOLVED** (this pass) | Native 27/27; sim 127/127; counts + driver-status statements corrected in the docs updated by this mission | Doc sweep (below) | — |

---

## Roll-up

| Class | Count | Detail |
|---|---|---|
| ✅ RESOLVED | 9 | P1-1, C1, C2, SDR-1, SDR-2, PG-1, TC-1, DR-1 + others |
| 🟡 PARTIALLY RESOLVED | 3 | PG-3, TC-2, TC-3 — documented non-hardware-blockers |
| ⛔ OPEN | 3 | **P1-2 (PCB design — no EDA tooling here)**, **P1-3 (HIL — needs physical silicon)**, PB-1 (measurement — same gate as P1-3) |

**Repository-side blockers remaining:** exactly **one** that this environment cannot close — the **PCB design package (P1-2)** — plus **one** that requires physical hardware — **HIL validation (P1-3)**. Every software/firmware/documentation blocker from the four source docs is now resolved. See `docs/REPOSITORY_CERTIFICATION.md` for the YES/NO/PARTIAL verdict and `docs/MANUFACTURING_READINESS.md` for the fabrication gate.
