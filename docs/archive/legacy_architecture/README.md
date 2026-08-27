# Off-Grid Swarm — V1 Deployment Hardware Package

**Rev A0 · 2026-08-13 · Owner: Hardware Architecture**

This directory is the **complete, definitive V1 deployment hardware package** for the floating **buoy node** (Assam / Brahmaputra basin, 6-month unattended monsoon operation). It supersedes the V0 documentation in `hardware/` for build purposes and implements the design in `docs/V1_HARDWARE_ARCHITECTURE.md`.

## Document map

| # | Document | Deliverable |
|---|---|---|
| 01 | `01_final_hardware_architecture.md` | Final hardware architecture (system, selection, interfaces) |
| 02 | `02_bill_of_materials.md` | Complete BOM — justification, alternatives, failure modes, cost per component |
| 03 | `03_pcb_block_diagram.md` | Carrier PCB block diagram, pin map, layout rules |
| 04 | `04_power_architecture.md` | Power rails, states, sleep budget, DC-DC |
| 05 | `05_solar_sizing.md` | Solar sizing calculations |
| 06 | `06_battery_life.md` | Battery life calculations |
| 07 | `07_charging_architecture.md` | Charging architecture |
| 08 | `08_protection_circuitry.md` | Protection circuitry (fault matrix) |
| 09 | `09_waterproofing.md` | Waterproofing strategy + validation |
| 10 | `10_corrosion_mitigation.md` | Corrosion mitigation strategy |
| 11 | `11_mechanical_enclosure.md` | Mechanical enclosure design (float, deck, buoyancy) |
| 12 | `12_sensor_mounting.md` | Sensor mounting design + calibration |
| 13 | `13_manufacturing_plan.md` | Manufacturing plan (phases, suppliers, test) |
| 14 | `14_cost_optimization.md` | Cost optimization plan (volume curves, levers) |
| BOM | `BOM_FINAL.md` | Purchase-ready ordering list (kit qty, suppliers, verify-at) |
| Pins | `PIN_MAPPING.md` | Authoritative ESP32-S3 pin assignment (source: `hal_interface.h`) |
| Wiring | `WIRING_DIAGRAMS.md` | Wire-for-wire interconnect (incl. Vext gate, GPIO15 HIGH=ON) |
| Procurement | `PROCUREMENT_GUIDE.md` | Ordering waves, supplier channels, receiving inspection |
| Assembly | `ASSEMBLY_GUIDE.md` | Bench → carrier → enclosure → float/mooring build sequence |
| Calibration | `SENSOR_CALIBRATION_GUIDE.md` | Sensor calibration procedure |
| Bring-up | `FIRST_POWER_ON_CHECKLIST.md` | Stage-gated first power-on checklist |
| Field | `FIRST_FIELD_TEST_CHECKLIST.md` | Pre-deployment field checklist |

## Key numbers (single source of truth)

| Metric | Value | Where |
|---|---|---|
| Node type | Floating buoy, foam-filled HDPE float + IP68 deck box | 11 |
| MCU | ESP32-S3-WROOM-1-N8 on custom carrier PCB | 01, 03 |
| Radio | SX1262 @ 865–867 MHz (India SRD), +22 dBm | 01 |
| Battery | 2 × LiFePO4 18650 parallel = 6400 mAh / ~20 Wh | 04, 06 |
| Solar | 6 V / 2 W marine PET panel, CN3152 charger | 05, 07 |
| Stage sensor | MS5837-30BA01 submersible probe at riverbed | 01, 12 |
| Daily energy load | ≈ 32 mAh/day (5-min cycle, deep sleep) | 04, 06 |
| Zero-solar reserve | ≈ 200 days nominal / ≈ 153 days derated (6-month mandate needs solar) | 06 |
| Harvest margin | ≈ 8–30× daily load at 1–3 PSH | 05 |
| Sleep current target | ≤ 30 µA | 04 |
| Unit cost | ≈ $85 (1-off) → ≈ $58 (100-off target) | 02, 14 |

## Status tag legend (used throughout)

- **[VERIFIED]** — confirmed from repository content, live build/run, or datasheet/search.
- **[INFERRED]** — derived from datasheets, typical practice, or physics.
- **[PROPOSED]** — a design choice made in this package.
- **[UNKNOWN]** — no evidence available; flagged for bring-up (roadmap gaps G1–G17).

## References

- `docs/V1_HARDWARE_ARCHITECTURE.md` — buoy architecture rationale and physics (stage vs freeboard)
- `docs/V1_FIELD_PROTOTYPE_HARDWARE.md` — pole-prototype design (power chain reused here)
- `docs/DEPLOYMENT_ROADMAP.md` — gaps G1–G15 · `docs/HARDWARE_SOFTWARE_GAP_ANALYSIS.md` · `docs/REPOSITORY_TRUTH_REPORT.md`
- `hardware/` (V0) — legacy wiring + BOM; superseded for V1 builds
- `firmware/include/hal_interface.h` — verified 13-pin map (unchanged)
