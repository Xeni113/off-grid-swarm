# V1 carrier PCB — stackup & layout constraints (design inputs)

**Status: [DESIGN INPUTS]** — every value is either repo-cited or explicitly marked **fab-confirm** (to be locked with the fabricator during design). Nothing here is an invented requirement; defaults are industry-standard class-2.

## 1. Stackup

| Parameter | Value | Source / basis |
|---|---|---|
| Layers | 2 | `BOM_FINAL.md` row 2 ("2-layer ~60×40 mm ENIG") |
| Thickness | 1.6 mm FR4 | `03_pcb_block_diagram.md` (50 Ω calc uses 1.6 mm FR4) |
| Finish | ENIG | `BOM_FINAL.md` row 2 |
| Copper weight | 1 oz outer | fab-confirm (JLCPCB standard) |
| Solder mask | green, both sides | fab default |
| Silkscreen | top + bottom | — |

## 2. Impedance-controlled RF

| Item | Value | Source / basis |
|---|---|---|
| 50 Ω trace width | ≈ 2.8 mm on 1.6 mm FR4 @ 865 MHz | `03_pcb_block_diagram.md` §4 ("width for 1.6 mm FR4 ≈ 2.8 mm at 865 MHz") |
| Trace type | coplanar waveguide with ground pour (preferred) | RF practice; confirm with fab |
| Antenna keepout | no copper under the whip; antenna at board edge | `03_pcb_block_diagram.md` |
| Module-to-SMA pigtail | keep ≥ 5 mm clear of antenna; or use the trace | `03_pcb_block_diagram.md` |
| GND stitching | via fence along the RF trace | RF practice; fab-confirm |

## 3. General clearances / spacing (class-2 defaults — confirm with fab)

| Item | Value |
|---|---|
| Min trace / space | 5 mil / 5 mil (0.127 mm) — JLCPCB standard |
| Min via | 0.3 mm drill / 0.6 mm pad — fab default |
| Pad-to-trace clearance | ≥ 0.15 mm |
| Silkscreen-to-pad | ≥ 0.2 mm (or fab rule) |
| Board edge margin | ≥ 0.5 mm (no copper in edge zone unless routed) |

## 4. Signal-integrity rules

- **SPI (radio):** short traces (< 25 mm), matched-length group NSS/SCK/MOSI/MISO where practical; keep away from the RF trace and panel leads (`03_pcb_block_diagram.md`: "SPI @ 8–10 MHz, short traces").
- **I2C:** 100 kHz for the 10 m probe cable; 2.2 kΩ pull-ups to 3V3_ALWAYS; 100 Ω series per branch; probe branch routed to the connector with the shield drain tied to GND at the connector.
- **ADC:** battery/solar divider mid-points routed directly to GPIO1/GPIO2 with a small cap (nF-class) to GND at the MCU — ratio must stay exactly 1:1 / 2:1 (firmware-locked FSR).
- **Decoupling:** 100 nF per supply pin at the ESP32-S3 module; EN RC per Espressif datasheet; 100 nF on SX1262 VCC through the LC filter (`03_pcb_block_diagram.md`); bulk 10 µF on 3V3_ALWAYS (boost output, fab-confirm value per TPS61023 datasheet).
- **VEXT gate:** keep GPIO15 trace short to Q2 gate; gate pull-up (1 k) to 3V3_ALWAYS; place Q1/Q2 adjacent.

## 5. Power-integrity / thermal

- 3V3_ALWAYS pour on top layer; VBAT and GND pours generous (1 A boost path).
- TPS61023 inductor (4.7 µH, I_sat ≥ 1 A) as close to the IC as the datasheet layout guide; keep the switch node small.
- CN3152 placed near the panel connector; SS34 + 6.8 V TVS at the connector edge (ESD entry).
- MS5837 probe VEXT branch: 500 mA PTC (BOM row 15 note) before the connector.

## 6. Mechanical

- Outline ~60×40 mm (`BOM_FINAL.md` row 2), 4× M3 mounting holes per `11_mechanical_enclosure.md`.
- Board height budget must clear the IP68 box (150×100×70) interior with glands and panel shadow (`V1_PCB_REQUIREMENTS.md` MEC-1/2/3).
- Cells live in the hull, not on the board — battery connects via the PCM'd harness (MEC-3).

## 7. Verification at design time

Run: ERC (schematic), DRC (layout), impedance check on the RF trace, netlist diff vs `connectivity_netlist.csv`, pin diff vs `hal_interface.h`, then export Gerbers + drill + BOM positions + fab drawing → `design_checklist.md`.
