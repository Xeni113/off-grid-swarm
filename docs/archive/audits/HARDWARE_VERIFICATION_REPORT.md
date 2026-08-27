# HARDWARE_VERIFICATION_REPORT — Phase 5 (design-rule verification)

**Date:** 2026-08-17 · **Author:** Principal Systems Engineer
**Method:** the eight mandated checks are specified here as **requirement-coverage** items (each mapped to a frozen requirement) plus their **design-time execution** status. Because the PCB design does not exist (P1-2 — no EDA tooling in this environment), no ERC/DRC has run; the checks below are the executable spec for when the design lands in `design_checklist.md` gate 5.
**Status legend:** ✅ requirement locked · ⛔ execution pending design

| # | Check | Requirement (source) | Coverage | Execution |
|---|---|---|---|---|
| 1 | **Power integrity** | VBAT → 3 A PTC → TPS61023 → 3V3_ALWAYS; VEXT switched; divider ratios 1:1/2:1 firmware-locked; sleep budget ≤ 30 µA (`04_power_architecture.md`; `V1_PCB_REQUIREMENTS.md` PWR-1/2/5/8) | ✅ | ⛔ DRC/current-density review at design time; bench rail measurement after assembly (bench plan) |
| 2 | **Decoupling** | 100 nF per ESP32-S3 supply pin; EN RC; 100 nF through LC filter on SX1262 VCC; bulk cap on 3V3_ALWAYS (`03_pcb_block_diagram.md`; `stackup_and_constraints.md` §4) | ✅ | ⛔ DRC + layout review |
| 3 | **RF routing** | 50 Ω trace ≈ 2.8 mm (1.6 mm FR4) or short pigtail; SPI ≤ 8–10 MHz short traces; RF group isolated (`03_pcb_block_diagram.md`; ANT-1/3) | ✅ | ⛔ impedance check at design time; G5 radio loopback after assembly |
| 4 | **Antenna clearance** | no copper under whip; antenna at board edge; feed ≥ 5 mm clear (`03_pcb_block_diagram.md`; ANT-2) | ✅ | ⛔ keepout DRC + visual review |
| 5 | **Battery safety** | PCM (2.5 V UVP) + 3 A PTC; cells in hull, harness-only connection; no field-swappable raw-cell connector (`BOM_FINAL.md` rows 6–8; `V1_PCB_REQUIREMENTS.md` CON-4) | ✅ | ⛔ schematic review (polarity, fuse placement); M0 bench test |
| 6 | **Charging safety** | CN3152 (3.65 V LiFePO4 termination); SS34 blocking + 6.8 V TVS; panel polarity marked (`BOM_FINAL.md` rows 10/14; PWR-3) | ✅ | ⛔ schematic review; G5 charging test on bench |
| 7 | **Reverse polarity** | SS34 (panel block) + 6.8 V TVS clamp; battery harness keyed/polarized at PCM; USB-C ESD (`BOM_FINAL.md` rows 5/14; `03_pcb_block_diagram.md`) | ✅ | ⛔ schematic review + bench polarity test |
| 8 | **Brownout handling** | chemistry window 2.8–3.4 V (`power_manager.cpp`); 2.5 V PCM lockout; firmware deep-sleep at threshold, no reset loop (`06_battery_life.md` §6; `ASSET_PROTECTION_TEST_PLAN.md` T18) | ✅ (firmware) | ⛔ **no physical evidence** — bench brownout test pending (P1-3) |

## Roll-up

| Check | Firmware/requirements | Physical evidence |
|---|---|---|
| 1–7 | ✅ locked, spec'd | ⛔ pending design + bench |
| 8 | ✅ firmware path exists (deep sleep wired, radio sleep, thresholds) | ⛔ zero measured evidence — P1-3 |

**Honest statement:** nothing in this report is claimed as a passed DRC/ERC or a measured electrical property. The eight checks are the verification contract; their execution is gated on the PCB design (P1-2) and the bench build (P1-3). The only currently-executed verification items are the firmware-level ones: native **34/34** (incl. FADCR simulator parity), ESP32 build **SUCCESS**, and the driver datasheet-vector math (see `docs/SENSOR_IMPLEMENTATION_REPORT.md`, `docs/FADCR_FIRMWARE_REPORT.md`).
