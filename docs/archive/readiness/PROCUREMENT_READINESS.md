# PROCUREMENT READINESS — Off-Grid Swarm V1

**Auditor:** Lead Systems Engineer / Independent Technical Auditor
**Date:** 2026-08-16 · **Verdict:** **NOT READY for full-buoy procurement — PARTIALLY READY for a bench-rig / V1.0-sensor-subset procurement.**

The documentation package is complete (BOM, pin map, wiring, power, enclosure, assembly, procurement). What blocks full procurement is **not missing documentation** — it is (a) hardware the firmware cannot use (MS5837/BME280), (b) a carrier PCB that has no design files, and (c) zero hardware-in-loop verification of any electrical claim.

---

## 1. Checklist

| Item | Status | Evidence |
|---|---|---|
| BOM complete | ✅ | `docs/hardware/BOM_FINAL.md` (28 line items, kit quantities, suppliers, verify-at, cost roll-up ≈ $454 base / $484 with V1.1) |
| BOM purchasable as-built | ✅ **(P1 gate lifted 2026-08-17)** | Rows #15 (MS5837) and #18 (BME280) now have in-tree drivers (G16/G17); native 27/27 + ESP32 build green — see `SENSOR_IMPLEMENTATION_REPORT.md`. Remaining gate: carrier PCB (P1-2) |
| BOM purchasable as-designed | ❌ **P1** | Row #2 (carrier PCB) has **no schematic/Gerber** in the repo — only a block diagram (`03_pcb_block_diagram.md`). Cannot send the board to fab |
| Pin mapping complete | ✅ | `PIN_MAPPING.md` (source of truth `hal_interface.h`, 13 base + 6 V1.1 pins, cross-checked against HIG/PCB docs) |
| Wiring complete | ✅ | `WIRING_DIAGRAMS.md` (power tree, SPI, I2C, Vext gate HIGH=ON, ultrasonic, ADC dividers, V1.1 add-ons, continuity smoke test) |
| Power calculations complete | ✅ (documented) / ⚠ (unverified) | `04_power_architecture.md` (32 mAh/day), `05_solar_sizing.md` (8–37× margin), `06_battery_life.md` (200 d nominal / 153 d derated). **Assumes ≤30 µA sleep; the radio is now commanded to sleep (fix 2026-08-16) but the current has never been measured** |
| Enclosure defined | ✅ (textual) / ⚠ (no drawings) | IP68 junction box 150×100×70, HDPE float 300 Ø × 500, glands-down, Gore vent, ballast/trim (11_mechanical_enclosure.md). Mechanical DXF deliverables are **PROPOSED, to be generated with the fab order** |
| Assembly defined | ✅ | `ASSEMBLY_GUIDE.md` (bench → carrier → enclosure → float/mooring, 6–8 h first node, stage gates) |
| Procurement plan | ✅ | `PROCUREMENT_GUIDE.md` (two waves, dual-sourcing policy, receiving inspection, cost roll-up) |
| Bench rig path | ✅ | DevKitC-1 + breadboard path fully defined and **firmware-supported** (JSN-SR04T + MPU6050 + SX1262) |
| HIL verification evidence | ❌ **P1** | Zero physical builds; `TEST_RESULTS.md` HIL list explicitly states nothing electrical is verified |
| Field data | ❌ (expected) | `field-tests/` contains templates only; no range/battery/hops results |

---

## 2. What you CAN purchase today (unblocked)

1. **Bench rig** (DevKitC-1, PSU, µCurrent, multimeter, breadboard, SX1262 module, JSN-SR04T-2.0, MPU6050) — the firmware supports all of it (34/34 native incl. FADCR parity, ESP32 build PASS). This is the correct first order: it is what the ASSEMBLY_GUIDE Stage A and the HIL procedure require.
2. **V1.0 sensor subset nodes** (ultrasonic + IMU + radio + power chain + enclosure) — usable with shipped firmware, with the caveat that a *floating* buoy cannot measure absolute stage with ultrasonic alone (the V1 architecture's own analysis); stage function requires G16/G17.

## 3. What blocks full-buoy purchase (exact blockers)

- **B1 — MS5837/BME280 have no firmware drivers (G16/G17).** **CLOSED 2026-08-17** — drivers implemented + tested (`docs/SENSOR_IMPLEMENTATION_REPORT.md`); the primary stage measurement now ships in firmware. Purchase gate lifted (`docs/FINAL_PROCUREMENT_PACKAGE.md`).
- **B2 — No carrier-PCB design files.** The BOM orders a PCB that does not exist yet. A schematic must be produced (roadmap Phase 2) before the fab order. The bench-rig path is unaffected.
- **B3 — No HIL evidence.** Every electrical claim (sleep current, radio range, ADC calibration, Vext polarity on a real board, brownout behavior) is unverified. The ≤30 µA / 32 mAh/day power budget and the 200-day endurance figure remain targets until the ASSEMBLY_GUIDE Stage-A measurements are taken.

## 4. Recommendation

Place the **bench-rig order** now (≈ $77, §5 of `PROCUREMENT_GUIDE.md`) and execute ASSEMBLY_GUIDE Stage A. **B1 is closed (2026-08-17):** probe + BME280 are purchaseable. **B2 (carrier-PCB design, P1-2) is the remaining gate** — do not order the carrier PCB until the design exists and `design_checklist.md` gates 1–5 pass. Full-buoy procurement readiness is conditional on the PCB design (design inputs ready in `hardware/pcb/`) and bench HIL.
