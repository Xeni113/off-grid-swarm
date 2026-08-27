# PCB_INPUT_VALIDATION — V1 PCB Mission (Phase 1)

**Date:** 2026-08-17 · **Author:** Lead Hardware Architect / Independent Technical Auditor
**Purpose:** re-validate the frozen architecture that the carrier PCB must realize, every item traced to repository evidence. No new engineering decisions introduced.
**Authority:** `docs/HARDWARE_FREEZE_REVIEW.md` (selections) · `docs/hardware/BOM_FINAL.md` (ordering list) · `firmware/include/hal_interface.h` (pin authority) · `docs/hardware/PIN_MAPPING.md` · `docs/V1_PCB_REQUIREMENTS.md` (binding spec) · `docs/BLOCKER_STATUS_MATRIX.md` (P1 status).

---

## 1. Frozen components → PCB input validation

| Subsystem | Frozen selection | Evidence | PCB input status |
|---|---|---|---|
| **MCU** | ESP32-S3-WROOM-1-N8 (8 MB, no PSRAM); module, **no devkit** | `HARDWARE_FREEZE_REVIEW.md` FINAL MCU; `BOM_FINAL.md` row 1; `V1_PCB_REQUIREMENTS.md` MCU-1 | ✅ **VALIDATED** — 13 base HAL pins frozen (GPIO 1,2,4,5,6,7,8,9,10,11,12,13,14,15), all RTC-GPIO; V1.1 pins 16/18/21/47/48 to J7 |
| **LoRa** | Ebyte **E22-900M30S** (SX1262 + PA), 865–867 MHz; Waveshare HAT **rejected** (C1 resolution) | `HARDWARE_FREEZE_REVIEW.md` FINAL LORA; `BOM_FINAL.md` row 3; `V1_PCB_REQUIREMENTS.md` RF-1 | ✅ **VALIDATED** — SPI 8/9/10/11, RST 12, BUSY 13, DIO1 14; always-on 3V3 via LC filter; SMA 50 Ω path |
| **Power** | TPS61023 boost 3.3 V PFM; 4.7 µH; input window 2.8–3.4 V | `BOM_FINAL.md` row 9; `V1_PCB_REQUIREMENTS.md` PWR-1/2 | ✅ **VALIDATED** — VBAT_SW via F1 3 A PTC; FB divider per datasheet; no substitution |
| **Battery** | 2× LiFePO4 18650 3200 mAh **parallel** (6400 mAh) + PCM (2.5 V UVP) | `BOM_FINAL.md` rows 6–7; `06_battery_life.md`; `V1_PCB_REQUIREMENTS.md` PWR-1, MEC-3 | ✅ **VALIDATED** — cells live in the hull, wired to deck box; PCM-protected side only on-board |
| **Solar** | 6 V / 2 W PET marine laminate; CN3152 LiFePO4 charger (3.65 V term) | `BOM_FINAL.md` rows 10–11; `HARDWARE_FREEZE_REVIEW.md` FINAL SOLAR/CHARGE | ✅ **VALIDATED** — SS34 blocking diode + 6.8 V TVS; charger at panel edge |
| **Sensors** | MPU6050 (I2C 0x68, VEXT) · MS5837-30BA01 (0x76, VEXT+PTC) · BME280 (0x77, always-on) · JSN-SR04T-2.0 (TRIG 6/ECHO 7, VEXT) | `BOM_FINAL.md` rows 15–18; `PIN_MAPPING.md` §2; drivers in `firmware/src/drivers/` (**G16/G17 implemented, 27/27 native**) | ✅ **VALIDATED** — addresses 0x68/0x76/0x77 no conflict; BME280 SDO→3V3 hard-strapped on PCB; echo level ≤3.3 V is a **bench-verify open item** (G5) |
| **Programming** | USB-C native USB primary; EN/IO0/3V3/GND test points fallback | `V1_PCB_REQUIREMENTS.md` PRG-1; `03_pcb_block_diagram.md` | ✅ **VALIDATED** — F3 500 mA PTC + ESD on VBUS |
| **Debug** | 0.1" header: UART0 TX/RX, 3V3, GND + radio RST/BUSY/DIO1 + ADC/VEXT TPs | `V1_PCB_REQUIREMENTS.md` DBG-1/2; `BOM_FINAL.md` §5 | ✅ **VALIDATED** — required for provisioning + G5 bench verification map |

## 2. Error-containment gate (pre-design)

| Check | Result | Evidence |
|---|---|---|
| No unresolved hardware contradictions | ✅ | `CONTRADICTION_REPORT.md` C1–C12 — all hardware-relevant contradictions resolved (C1 LoRa variant, C3 band, C5 radio sleep, C6 divider ratios); nothing open blocks layout |
| Sensor integration completed | ✅ | G16/G17 drivers + telemetry wired — `SENSOR_STACK_COMPLETION_REPORT.md`; native **34/34** (incl. FADCR port) |
| Firmware builds | ✅ | ESP32-S3 **SUCCESS** (RAM 7.5 %, Flash 13.8 %), no warnings — re-run 2026-08-17 |
| Tests pass | ✅ | native 34/34 · sim 127/127 · ESP32 build SUCCESS — re-run 2026-08-17 |

**Gate verdict: PASS** — proceed to schematic design.

## 3. Design-input package readiness (what the EDA pass consumes)

`hardware/pcb/` (2026-08-17): `connectivity_netlist.csv` (verified) → converted to `hardware/pcb/v1/netlist_input.kicad.xml` (KiCad netlist XML structure, pin labels per firmware authority) · `stackup_and_constraints.md` (60×40 mm, 2-layer, ENIG, 1.6 mm FR4, 50 Ω ≈ 2.8 mm/865 MHz) · `placement_plan.md` (P1–P11 binding constraints) · `fab_notes.md` · `design_checklist.md` (6 acceptance gates) · `docs/V1_PCB_REQUIREMENTS.md` (MCU/SX1262/power/sensors/connectors/headers/RF/waterproofing/mechanical).

**Validation verdict: the frozen architecture is fully validated and internally consistent. The remaining missing artifact is the schematic/layout/Gerber design itself (P1-2), which requires an EDA toolchain — see `docs/SCHEMATIC_BLOCKERS.md`.**
