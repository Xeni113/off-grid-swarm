# HARDWARE_FREEZE_DECISION — Phase H

**Date:** 2026-08-17 · **Author:** Independent Technical Auditor
**Inputs:** `docs/HARDWARE_FREEZE_REVIEW.md` (A) · `docs/SENSOR_DRIVER_READINESS.md` (B) · `docs/TELEMETRY_PIPELINE_AUDIT.md` (C) · `docs/PCB_READINESS_AUDIT.md` + `docs/V1_PCB_REQUIREMENTS.md` (D) · `docs/V1_BENCH_PROTOTYPE_PLAN.md` (E) · `docs/POWER_BUDGET_REVIEW.md` (F) · `docs/PROCUREMENT_GATE_REVIEW.md` (G) · `docs/CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md` (prior P0/P1 register).

> **UPDATE 2026-08-17 (same day, after this decision was written):** the **G16/G17 sensor-driver gate (P1-1) was RESOLVED IN CODE** — `firmware/src/drivers/ms5837.{h,cpp}` + `bme280.{h,cpp}`, native suite **27/27 PASS**, ESP32-S3 build **SUCCESS** (RAM 7.5 %, Flash 13.8 %), telemetry fields `stage`/`baro`/`rh` wired. Evidence: `docs/SENSOR_IMPLEMENTATION_REPORT.md` + `docs/BLOCKER_STATUS_MATRIX.md` P1-1. The verdict below therefore stands with **P1 = 2** (P1-2 PCB design package, P1-3 HIL validation) instead of 3; the sensor-stack and telemetry-chain criteria are now **met** (2 of 7 → the decision conclusion — **NOT READY** — is unchanged).
> **UPDATE 2026-08-17 (FADCR):** the **FADCR firmware port landed** — `firmware/src/fadcr_router.h` wired through `lora_manager.cpp` (ROUTE_ADV learning/rebroadcast, directed forwarding, failover + flood fallback, sink semantics), with **simulator parity proven by 152-op replay** (`tests/fadcr_parity/run_parity.py` PASS). Native suite **34/34 PASS**, ESP32 SUCCESS (RAM 9.4 %, Flash 13.9 %), 0 warnings; sim 127/127 unchanged. The "telemetry chain complete / FADCR sim-only" cell below is therefore **met for routing** (FADCR in firmware); the remaining telemetry-chain gap is the gateway bridge (serial egress) + no per-hop ACK — both feature/field items, not repository blockers. Evidence: `docs/FADCR_FIRMWARE_REPORT.md` + `docs/FADCR_TRACEABILITY.md`.

---

## FINAL VERDICT: **NOT READY** — Hardware Design Freeze is **not** declared.

Two-layer finding, stated precisely so no one over- or under-reads it:

1. **Component-selection freeze: ACHIEVED by this review.** Every architecture-level choice has converged to exactly one part with evidence — MCU (ESP32-S3-WROOM-1-N8), LoRa (Ebyte E22-900M30S @ 865–867 MHz, the C1 ambiguity resolved here), IMU (MPU6050), water sensor (MS5837-30BA01), baro/RH (BME280), battery (2× LiFePO4 3200 mAh = 6400 mAh), solar (6 V/2 W PET), charger (CN3152), boost (TPS61023). There is **no remaining multiple-choice architecture** in the V1 package.
2. **Hardware DESIGN freeze (the milestone that gates manufacturing and fleet procurement): NOT MET.** Three P1 gates are open; per the mission's decision criteria, P1 must equal 0.

---

## Decision criteria check

| Criterion | Required | Actual | Status |
|---|---|---|---|
| P0 findings | 0 | **0** — reproducibility repaired (campaign harness + outputs committed, both campaign reports regenerated and verified) | ✅ |
| P1 findings | 0 | **2** — P1-2 PCB design package; P1-3 HIL validation (**P1-1 resolved in code 2026-08-17**, see banner above) | ❌ |
| No unresolved architecture contradictions | none | C1 (LoRa module variant) **resolved in this review**; remaining items are documented, non-blocking (GPS add-on class, Arduino-vs-ESP-IDF runtime) | ✅ (selections) |
| Sensor stack complete | complete | **JSN-SR04T + MPU6050 + MS5837 + BME280 complete** (G16/G17 landed 2026-08-17); GPS(opt.) driver ships | ✅ |
| Telemetry chain complete | complete | chain green for the shipped sensor set; **stage data flows** (G16/G17 wired into telemetry/packet, 2026-08-17); FADCR sim-only; gateway serial-only | ✅ (sensors) · ❌ (FADCR/gateway) |
| PCB requirements complete | complete | `V1_PCB_REQUIREMENTS.md` ✅ (requirements) — but **no schematic/layout/Gerbers** exist | ❌ (design) |
| Procurement package complete | complete | bench path ✅ purchaseable; **MS5837 + BME280 rows gated**, carrier PCB gated | ❌ |

**Criterion score: 1 of 7 met.** Per the mission rule — "Never claim readiness without satisfying all criteria" — readiness is **not** declared.

---

## The three open P1 gates (exact blockers to freeze)

| P1 | Block | Evidence | What closes it |
|---|---|---|---|
| ~~P1-1~~ | MS5837 (primary stage) and BME280 had **no firmware drivers** | grep 0 matches (pre-fix) | **RESOLVED 2026-08-17** — `firmware/src/drivers/ms5837.{h,cpp}` + `bme280.{h,cpp}`, 27/27 native, ESP32 build green, `stage`/`baro`/`rh` wired; see `BLOCKER_STATUS_MATRIX.md` P1-1 |
| **P1-2** | **No PCB design package** — the BOM orders a carrier board that has no schematic, layout, or Gerbers | glob 0 hits for any design-tool artifact; `PCB_READINESS_AUDIT.md` | Full requirements spec done: `V1_PCB_REQUIREMENTS.md` (MCU/SX1262/power/sensors/connectors/headers/RF/waterproofing/mechanical + 6 acceptance gates) — design is a downstream engineering task |
| **P1-3** | **No hardware-in-the-loop validation** — zero physical nodes; every electrical claim (≤30 µA sleep, TX/RX mA, ADC cal, brownout) is **[ESTIMATED]/[UNKNOWN]** | `TEST_RESULTS.md` HIL list; `POWER_BUDGET_REVIEW.md` (no `[MEASURED]` value exists) | `V1_BENCH_PROTOTYPE_PLAN.md` — build ONE breadboard node; the sleep-current measurement is the headline exit criterion |

**P0 status (for the record):** the earlier reproducibility P0 (campaign reports without scripts/datasets) is **closed** — `simulation/campaigns.py` committed, raw outputs in `simulation/output/`, both reports regenerated from the harness, verified byte-for-byte on the default-layout experiments (2026-08-16). This review found **no new P0**.

---

## What IS true today (so the project can move)

- Firmware builds and tests green: **sim 127/127 · native 20/20 · ESP32-S3 build SUCCESS (RAM 7.5 %, Flash 13.6 %)** — re-verified 2026-08-16.
- The V1 architecture is **internally coherent and fully documented** (15-file `docs/hardware/` package + `V1_HARDWARE_ARCHITECTURE.md`); the radio-sleep fix (G10) and hop-budget alignment (C1) are in the shipped code.
- The **bench path is purchaseable today** (≈ $454 bench+kit) and is the correct next order: it produces the P1-3 measurements and validates the frozen radio before fleet quantity.
- The repository remains **explicitly NOT FROZEN** (consistent with the banner in `V1_HARDWARE_ARCHITECTURE.md`).

## Recommended execution order to reach the freeze gate

1. ~~**G16/G17 drivers** — **DONE 2026-08-17** (`SENSOR_IMPLEMENTATION_REPORT.md`); gate lifted.~~
2. **Bench node build + HIL measurements** (`V1_BENCH_PROTOTYPE_PLAN.md`) — closes P1-3 and re-baselines `POWER_BUDGET_REVIEW.md` with `[MEASURED]` values.
3. **Carrier PCB design** against `V1_PCB_REQUIREMENTS.md` + six acceptance gates — closes P1-2.
4. Re-run this decision: P1 = 0, sensor stack complete, telemetry chain complete, procurement package complete → then and only then declare **READY FOR HARDWARE FREEZE**.

*Repository truth over optimistic conclusions: the selections are frozen; the design is not ready to freeze.*
