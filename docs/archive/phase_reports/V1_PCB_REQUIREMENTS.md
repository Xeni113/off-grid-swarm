# V1_PCB_REQUIREMENTS — Carrier Board Specification (requirements only)

**Date:** 2026-08-17 · **Author:** Independent Technical Auditor
**Status:** **[REQUIREMENTS]** — this document defines what the carrier PCB must satisfy. **It is not a schematic and not a layout.** The design itself is the open P1-2 work item (`docs/PCB_READINESS_AUDIT.md`).
**Authority sources:** `firmware/include/hal_interface.h` (pin authority) · `docs/hardware/PIN_MAPPING.md` · `docs/hardware/03_pcb_block_diagram.md` · `docs/hardware/04_power_architecture.md` · `docs/hardware/09_waterproofing.md` · `docs/hardware/11_mechanical_enclosure.md` · `docs/hardware/12_sensor_mounting.md` · `docs/hardware/BOM_FINAL.md` · `docs/HARDWARE_FREEZE_REVIEW.md` (frozen selections).
Every requirement cites its source. Nothing below introduces a new engineering decision.

---

## 1. MCU section

| Req | Requirement | Source |
|---|---|---|
| MCU-1 | Mount **ESP32-S3-WROOM-1-N8** (8 MB flash, no PSRAM). No devkit. | `HARDWARE_FREEZE_REVIEW.md` FINAL MCU; `BOM_FINAL.md` row 1 |
| MCU-2 | Decoupling per Espressif module datasheet (100 nF per supply pin near the module; EN RC; USB-C ESD). | `03_pcb_block_diagram.md` (EN RC, USB-C ESD) |
| MCU-3 | All **13 base HAL pins** must route exactly per `hal_interface.h`/`PIN_MAPPING.md`: ultrasonic TRIG 6 / ECHO 7, VEXT_CTRL 15, I2C SDA 4 / SCL 5, SPI NSS 8 / SCK 9 / MOSI 10 / MISO 11, radio RST 12 / BUSY 13 / DIO1 14, battery ADC 2, solar ADC 1. | `hal_interface.h:14-27`; `PIN_MAPPING.md` |
| MCU-4 | Keep pins 0–21 on RTC-GPIO (wake-capability) — no routing that forces non-RTC alternatives. | `PIN_MAPPING.md` ("All pins 0–21 are RTC-GPIO"); `V1_HARDWARE_ARCHITECTURE.md` §1 |
| MCU-5 | V1.1 add-on pins (16 lid switch, 18 LED, 21 buzzer, 47/48 GPS UART) must be routed to test points/headers even if unpopulated. | `hal_interface.h:38-39`; `PIN_MAPPING.md` §V1.1; `BOM_FINAL.md` §4 |
| MCU-6 | 40 MHz SPI-capable routing from MCU to the radio (short, matched-length group where practical). | `03_pcb_block_diagram.md` (SPI 8–10 MHz, short traces) |

## 2. SX1262 section

| Req | Requirement | Source |
|---|---|---|
| RF-1 | Mount **Ebyte E22-900M30S** (SX1262 + PA). The Waveshare 868M HAT is **not** used. | `HARDWARE_FREEZE_REVIEW.md` FINAL LORA (C1 resolution) |
| RF-2 | Radio VCC on the **always-on 3.3 V rail** with an LC filter for radio-noise isolation; the radio is commanded to sleep by firmware — no VEXT switching. | `03_pcb_block_diagram.md` (LC filter, always-on); `04_power_architecture.md` |
| RF-3 | Control pins: NSS 8, SCK 9, MOSI 10, MISO 11, RST 12, BUSY 13, DIO1 14. DIO1 is the RX/TX interrupt and RTC-wake-capable. | `hal_interface.h`; `03_pcb_block_diagram.md` |
| RF-4 | Antenna port: SMA (male or female per the whip chosen) via 50 Ω trace or short pigtail; see Antenna Layout Constraints (§6). | `03_pcb_block_diagram.md`; `BOM_FINAL.md` row 4 |
| RF-5 | Antenna-line ESD: TVS on the antenna line (SMBJ6.0A-class) per BOM. | `BOM_FINAL.md` row 5; `02_bill_of_materials.md` row 3 |
| RF-6 | Radio reset/BUSY timeouts handled by firmware; the board must expose both pins on the debug header. | `FIRMWARE_ARCHITECTURE.md` (radio watchdog) |

## 3. Power section

| Req | Requirement | Source |
|---|---|---|
| PWR-1 | **Battery rail:** 2× LiFePO4 18650 3200 mAh **parallel** (6400 mAh) through **PCM (2.5 V UVP) + 3 A PTC** into the TPS61023. | `BOM_FINAL.md` rows 6–8; `06_battery_life.md` |
| PWR-2 | **Boost:** TPS61023 3.3 V PFM; 4.7 µH (I_sat ≥ 1 A) inductor; FB divider set for 3.3 V. Input window 2.8–3.4 V. | `BOM_FINAL.md` row 9; `04_power_architecture.md` |
| PWR-3 | **Solar:** CN3152 LiFePO4 charger (3.65 V termination); panel input via SS34 blocking diode + 6.8 V TVS clamp. | `BOM_FINAL.md` rows 10/14; `04_power_architecture.md` |
| PWR-4 | **VEXT gate:** DMG2305 P-FET (high-side) + 2N7002 N-FET inverter + gate resistors (10 k/1 k), driven by GPIO 15. Polarity per `power_manager.cpp` (HIGH = on). **Bench-verify polarity before field use (G5).** | `BOM_FINAL.md` row 12; `hardware/archive/README_V0.md` §2.2–2.3; `power_manager.cpp:18-22` |
| PWR-5 | **ADC dividers:** battery 1:1 (100 k/100 k or 1 M/1 M; FSR 6.2 V), solar 2:1 (200 k/100 k or 2 M/1 M; FSR 9.3 V). **Ratio is firmware-locked — never substitute.** 1 MΩ-class preferred for sleep leakage (1.7 µA vs 100 k). | `BOM_FINAL.md` row 13; `PIN_MAPPING.md`; `04_power_architecture.md` (1 MΩ dividers 1.7 µA) |
| PWR-6 | Battery and solar ADC channels: GPIO 2 = ADC1_CH1, GPIO 1 = ADC1_CH0 (ESP32-S3 mapping), 11 dB attenuation to match firmware FSR math. | `PIN_MAPPING.md`; `FINAL_ENGINEERING_AUDIT.md` (ADC channel correction) |
| PWR-7 | I2C bus: 2.2 kΩ pull-ups to 3.3 V, 100 Ω series resistors; 100 kHz for the 10 m probe cable. | `BOM_FINAL.md` row 13; `02_bill_of_materials.md` row 15 |
| PWR-8 | Total sleep-current target ≤ 30 µA on battery; the board must not add measurable always-on leakage beyond the budget items in `04_power_architecture.md` (divider, BME280 sleep, boost, RTC). | `04_power_architecture.md` §deep sleep; `POWER_BUDGET_REVIEW.md` |

## 4. Sensors section

| Req | Requirement | Source |
|---|---|---|
| SEN-1 | **MPU6050** on I2C 0x68, powered by **VEXT** (switched). | `BOM_FINAL.md` row 17; `03_pcb_block_diagram.md` |
| SEN-2 | **JSN-SR04T-2.0** on TRIG 6 / ECHO 7, powered by **VEXT**. Echo level must be ≤ 3.3 V (ESP32-S3 GPIOs are not 5 V tolerant) — add a divider if the fitted variant echoes at 5 V; verify on bench (open item). | `PIN_MAPPING.md` (open item); `HARDWARE_INTEGRATION_GUIDE.md` §1.2 |
| SEN-3 | **MS5837-30BA01 probe** on I2C 0x76, powered by **VEXT** through a 500 mA PTC; 10 m shielded cable via a probe connector/gland. **(Purchase-gated on G16 firmware — see `HARDWARE_FREEZE_REVIEW.md`.)** | `BOM_FINAL.md` row 15; `03_pcb_block_diagram.md` (Vext, 500 mA PTC) |
| SEN-4 | **BME280** on I2C 0x77, SDO strapped to 3.3 V on the PCB (address 0x77 — no jumper), powered by the **always-on** rail. **(Purchase-gated on G17.)** | `03_pcb_block_diagram.md` (SDO→3V3 = 0x77); `12_sensor_mounting.md` §4 |
| SEN-5 | I2C address freeze: **0x68 · 0x76 · 0x77** — no conflicts, no strapping ambiguity. | `03_pcb_block_diagram.md`; `RELEASE_v1.0_FREEZE.md` |

## 5. Connectors

| Req | Requirement | Source |
|---|---|---|
| CON-1 | Solar panel: 2-wire terminal/connector rated for the panel lead, polarity marked. | `BOM_FINAL.md` rows 11/28 |
| CON-2 | Probe: waterproof 2–4-wire connector for the 10 m shielded cable (I2C + VEXT + GND), with strain relief. | `BOM_FINAL.md` row 15; `12_sensor_mounting.md` |
| CON-3 | Ultrasonic: 4-wire connector (VCC, TRIG, ECHO, GND) sealed at the gland. | `BOM_FINAL.md` row 16; `WIRING_DIAGRAMS.md` §2 |
| CON-4 | Battery: soldered tabs or 2-pin JST with polarity keying — **no field-swappable connectors on the raw cell (PCM-protected side only).** | `BOM_FINAL.md` rows 6–7 |
| CON-5 | USB-C: provisioning/serial port with ESD + 500 mA PTC, isolated from the battery path (debug only). | `03_pcb_block_diagram.md` (USB-C ESD + 500 mA PTC) |

## 6. Programming / Debug headers

| Req | Requirement | Source |
|---|---|---|
| PRG-1 | Programming: USB-C (native USB on the S3) is the primary path; expose **EN, IO0 (boot), 3V3, GND** test points for serial flasher fallback. | `03_pcb_block_diagram.md`; `ASSEMBLY_GUIDE.md` Stage A |
| DBG-1 | Debug: 0.1" header exposing UART0 TX/RX (serial console), 3V3, GND — required for provisioning (node ID, sim mode) and field diagnostics. | `ASSEMBLY_GUIDE.md`; `README.md` (serial provisioning) |
| DBG-2 | Test points: battery ADC, solar ADC, VEXT, 3.3 V rail, radio BUSY/DIO1/RST — used by the G5 bench verification map. | `BOM_FINAL.md` §5 (G5 bench); `HARDWARE_INTEGRATION_GUIDE.md` bring-up checklist |

## 7. Antenna layout constraints

| Req | Requirement | Source |
|---|---|---|
| ANT-1 | 50 Ω controlled trace (1.6 mm FR4 @ 865 MHz ≈ 2.8 mm width) from module SMA to antenna edge, or keep the SMA pigtail ≥ 5 mm clear of the antenna. | `03_pcb_block_diagram.md` |
| ANT-2 | No copper under the antenna whip; antenna at the board edge; keep the feed line out of the splash zone in the enclosure. | `03_pcb_block_diagram.md`; `BUOYANCY_SURVIVAL_ANALYSIS.md` |
| ANT-3 | Antenna and panel leads separated from the SPI group to avoid coupling into the radio. | `03_pcb_block_diagram.md` |

## 8. Waterproofing constraints

| Req | Requirement | Source |
|---|---|---|
| WP-1 | Board conformal-coated 25–50 µm (silicone) on both sides after assembly. | `BOM_FINAL.md` row 23; `09_waterproofing.md` |
| WP-2 | All external wires leave through **3 glands** (solar, probe, antenna); cable entries are the weakest point — strain relief + adhesive-lined heat-shrink on the probe pot. | `BOM_FINAL.md` rows 20; `09_waterproofing.md` §3.3 |
| WP-3 | Board mounts in the IP68 deck box (150×100×70) with double gasket + Gore vent + desiccant; electronics operating range −20…+60 °C. | `BOM_FINAL.md` rows 19/21/22; `11_mechanical_enclosure.md` |
| WP-4 | BME280 must sense *cabin* air (pressure port open to box air, which equals ambient through the vent). | `12_sensor_mounting.md` §4 |

## 9. Mechanical constraints

| Req | Requirement | Source |
|---|---|---|
| MEC-1 | Board footprint ~**60×40 mm**, 2-layer, ENIG finish — matches the BOM fab row and the deck-box interior. | `BOM_FINAL.md` row 2; `11_mechanical_enclosure.md` |
| MEC-2 | Mounting: 4× M3 standoffs in the deck box; board clear of the gland bores and the panel shadow. | `11_mechanical_enclosure.md`; `12_sensor_mounting.md` |
| MEC-3 | Vibration/shock: no unsecured LiFePO4 cells in the deck box — cells live in the hull (water-cooled side), wired to the deck box. | `06_battery_life.md` §7; `BUOYANCY_SURVIVAL_ANALYSIS.md` |
| MEC-4 | Final assembly and soldering order per `ASSEMBLY_GUIDE.md` (passives → ICs with stencil → modules → headers). | `ASSEMBLY_GUIDE.md` |

---

## 10. Acceptance gates for the PCB design (when it exists)

1. **Pin audit:** schematic netlist matches `hal_interface.h` 13 base pins 1:1 (automated diff).
2. **Power review:** rail topology matches `04_power_architecture.md` (boost → 3.3 V always-on; VEXT switched; divider ratios exact).
3. **I2C review:** addresses 0x68/0x76/0x77 with correct strapping; pull-up/series values per BOM row 13.
4. **RF review:** antenna trace/pigtail per §7; TVS present.
5. **Manufacturability:** Gerbers + drill + BOM positions + fab drawing exist and pass a DRC; stencil matches.
6. **Bench bring-up:** `docs/V1_BENCH_PROTOTYPE_PLAN.md` checklist passes on the first assembled carrier before field quantity is ordered.

**This document does not fabricate the board.** The schematic/layout/Gerber package is the remaining P1-2 work item; until it exists, `BOM_FINAL.md` row 2 is not orderable (`docs/PCB_READINESS_AUDIT.md`).
