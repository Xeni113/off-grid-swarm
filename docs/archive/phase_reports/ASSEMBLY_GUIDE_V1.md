# ASSEMBLY_GUIDE_V1 — Phase 7

**Date:** 2026-08-17 · **Author:** Principal Systems Engineer
**Scope:** one V1 buoy node (bench rig first, then the carrier-board build once the PCB exists — P1-2). Supersedes/consolidates `docs/hardware/ASSEMBLY_GUIDE.md` (Stage A bench) and `docs/hardware/13_manufacturing_plan.md` into a single executable package. Parts per `docs/FINAL_PROCUREMENT_PACKAGE.md`.
**Prerequisites:** firmware gates green (`python -m platformio run -e esp32s3-devkitc-1` = SUCCESS), bench instruments on hand.

---

## 1. Assembly order

| Stage | What | Where | Inputs |
|---|---|---|---|
| A | Bench bring-up (breadboard) | bench | DevKitC-1, E22-900M30S, JSN-SR04T, GY-521, cells, bench PSU — **no PCB needed** |
| B | Probe build-up | bench | MS583730BA01-50 + epoxy pot + 10 m shielded cable (gel-filled sensor, pot in marine 2-part epoxy, strain relief + adhesive heat-shrink at the pot; `09_waterproofing.md` §3.3) |
| C | Carrier-board SMT (after PCB fab) | bench | PCB + stencil + passives + modules — soldering order in §2 |
| D | Full-node assembly (after board passes bench) | field | deck box, glands, panel, float, mooring — `11_mechanical_enclosure.md`, `12_sensor_mounting.md` |
| E | Water test (M0) | bench/tank | dunk 2 h @ 1 m, pressure decay, 10× thermal cycle (`09_waterproofing.md`) |

**Ordering rule:** A must pass before C is ordered in quantity; C must pass before D/E.

## 2. Soldering order (carrier board)

1. **Small passives + dividers** — resistors (divider ratios exact: battery 1:1, solar 2:1), 100 nF decouplers, 2.2 kΩ I2C pull-ups, 100 Ω series.
2. **ICs with stencil** — TPS61023 + 4.7 µH inductor + FB divider (per TI layout), CN3152, SS34, TVS (SMBJ6.0A, 6.8 V), DMG2305UX-7 + 2N7002.
3. **Modules** — ESP32-S3-WROOM-1-N8 (antenna keepout clear), E22-900M30S (RF edge) — reflow per datasheet profiles.
4. **By hand** — headers (debug/programming), USB-C, connectors (solar, probe, ultrasonic), test-point pins.
5. **Conformal coat** — 25–50 µm silicone both sides after functional bench test, before enclosure (row 23).

## 3. Inspection checklist (post-solder, pre-power)

| # | Check |
|---|---|
| I1 | Visual: solder joints, bridging (IC pitch), module alignment, antenna keepout clear |
| I2 | Continuity: VBAT → PTC → TPS61023 IN; 3V3_ALWAYS to all always-on pins; GND everywhere |
| I3 | Isolation: 3V3_ALWAYS vs VEXT with GPIO15 low (gate off) — no continuity |
| I4 | Divider ratios verified on board (battery mid ≈ VBAT/2; solar mid ≈ VIN_PANEL/3) |
| I5 | I2C pull-ups present (2.2 kΩ to 3V3_ALWAYS); no address conflicts (strapping: BME280 SDO→3V3 = 0x77) |
| I6 | Polarity marks: SS34, TVS, CN3152, USB-C, battery harness, panel connector |
| I7 | Antenna TVS present; RF trace/pigtail clear of copper and other traces |

## 4. Power-on checklist (current-limited, per Stage A)

| # | Step | Expected |
|---|---|---|
| P1 | Bench PSU current-limited (100 mA) → first power | no latch, no overcurrent |
| P2 | 3V3_ALWAYS rail | 3.3 V ± 3 % |
| P3 | VEXT with GPIO15 HIGH | VEXT = 3.3 V; sensors powered |
| P4 | VEXT with GPIO15 LOW | VEXT = 0 V (sensors isolated) |
| P5 | Serial console | banner + node ID at 115200 |
| P6 | I2C scan | addresses **0x68 / 0x76 / 0x77** present |
| P7 | Telemetry frame | `stage` (from probe), `baro`, `rh`, `fault` bits sane; probe+baro fault bits clear |
| P8 | Radio loopback (2 nodes) | RSSI/SNR logged; forwarding increments hops; dedup drops repeats |
| P9 | ADC cal | battery % within ±5 points of multimeter; solar mV tracks panel |
| P10 | **Deep-sleep current** | µCurrent on battery lead: **≤ 30 µA target** — the headline measurement (P1-3) |

## 5. Troubleshooting checklist

| Symptom | Likely cause | Action |
|---|---|---|
| No serial output | USB-C / CDC issue; wrong boot mode | Check USB cable; hold IO0 for flash; verify EN |
| No I2C devices | bus not started; pull-ups missing; address strapping | Confirm `Wire.begin(SDA,SCL)` in code; verify 2.2 kΩ pull-ups; recheck BME280 SDO→3V3 |
| 0x76 missing | probe cable I2C (10 m) integrity | Lower to 100 kHz; verify 2.2 kΩ pull-ups at far end; check shield drain |
| 0x77 missing but 0x76 present | BME280 strapping wrong | SDO to 3V3 (0x77), not GND (0x76) |
| `FAULT_PROBE` in frame | probe rejected at begin() (CRC/model gate) or read failed | Check PROM via debug print; verify part is MS5837-30BA (not 02BA); check cable |
| `FAULT_BARO` in frame | chip-id gate (0x60) failed | Verify it is a BME280, not BMP280 (0x58) |
| Battery % frozen | divider ratio wrong / attenuation | Confirm 1:1 ratio + 11 dB attenuation config |
| Charging never true | panel polarity / SS34 orientation | Verify SS34 cathode to CN3152 IN; panel in sun |
| Radio TX fails | SPI wiring; antenna | Check NSS/SCK/MOSI/MISO/RST/BUSY/DIO1; replace antenna |
| Reset loop on battery | brownout threshold | Drain with PSU to verify deep-sleep at 2.8 V, PCM at 2.5 V (`ASSET_PROTECTION_TEST_PLAN.md` T18) |
| Sleep current > 30 µA | radio not sleeping; VEXT leakage; divider set 100 k | Confirm radio `sleep()` on the wake trace; verify VEXT off; switch dividers to 1 MΩ class |

**Exit criteria:** P1–P10 all green with recorded numbers → the bench node closes P1-3 for the bench scope; the carrier board then repeats P1–P10 before field quantity (`design_checklist.md` gate 6).

---

## 6. Rework guidance

**Golden rule:** the carrier is a 2-layer, conformal-coated board with a firmware-locked pin map — rework only to the schematic truth (`hardware/pcb/v1/netlist_input.kicad.xml`). Any repair that changes connectivity must be re-verified against the netlist and re-tested through the P1–P10 checklist before the board goes near a deployment.

| Task | Technique | Notes |
|---|---|---|
| 0603 / SOT-23 (R, C, Q1, Q2, TVS, D1) | Hot-air rework (320–350 °C, small nozzle) or two-iron method; solder wick for removal | Inspect under magnification; verify polarity (D1 SS34 cathode, TVS, Q1/Q2 orientation per schematic) |
| USB-C (J3) | Hot-air 300–320 °C with preheat; use flux; align to pads before reflow | ESD clamp + F3 PTC must survive; re-test provisioning path |
| E22-900M30S (U2) / ESP32-S3 module (U1) | Hot-air rework ONLY when dead — modules are the most expensive parts; 8–10 s dwell, no force | After removal, clean pads with wick + flux; if pads lift, board is scrap (2-layer, no via repair) |
| Q1/Q2 VEXT gate circuit | Replace as a set (R11, R12 included); polarity per `power_manager.cpp` (GPIO15 HIGH = ON) | **Bench-verify rail polarity before field use (G5)** — a flipped gate is silent and fatal to the sensor rail |
| Solder bridges / shorts | Wick + flux; re-inspect with magnification; continuity-check the affected net group vs netlist | Never use excessive heat (> 3 s dwell on pads) |
| Damaged trace (scrape) | Bodge wire with kynar/silicone 30 AWG, conformal-coated after | Document the bodge in the build log; netlist diff must stay 1:1 |
| Probe connector (J2) gland / strain relief | Replace connector + re-pot the cable entry | The 10 m cable I2C integrity (G5) must be re-tested after any J2 rework |
| Conformal coating touch-up | Silicone 25–50 µm, brush-applied to the reworked area only; cure per datasheet | Full-board re-coat only if coating was damaged beyond the rework zone |
| Battery PCM / cells | **Never rework in the field or on the bench without a spot welder** — replace the PCM'd pack as a unit | Cell-level repair is out of scope; a damaged PCM is a new part (`BOM_FINAL.md` row 7) |
| Waterproofing (glands, gasket, vent) | No rework — replace the seal components (`BOM_FINAL.md` rows 19–21) | Any entry disturbed by rework fails the M0 water test until re-tested |

**Rework acceptance:** after any repair, re-run the affected P-checklist items and the netlist diff (gate 1 of `design_checklist.md`). A board that fails rework twice is scrapped — replacement cost ($3 PCB) is less than a field failure. Boards destined for water get **full P1–P10 + M0 water test**, never a partial re-test.
