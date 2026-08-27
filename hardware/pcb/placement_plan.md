# V1 carrier PCB — placement plan (design inputs)

**Status: [DESIGN INPUTS]** — placement constraints per functional block, derived from `docs/V1_PCB_REQUIREMENTS.md` and `docs/hardware/03_pcb_block_diagram.md`. Board ~60×40 mm, 2-layer.

## 1. Block map (top view, board edge references)

```
┌──────────────────────────────────────────────────────────────┐
│  J5 SOLAR      U4 CN3152      U3 TPS61023        BT1 harness │
│  (+SS34,TVS)   (panel edge)   (boost, L4.7uH)   (PCM'd cells)│
│                                                              │
│  U6 BME280 ── I2C bus ──┐                                    │
│                         ├── U1 ESP32-S3-WROOM-1-N8 (center)  │
│  U5 MPU6050 ── I2C ─────┘      (USB-C J3 at one edge)        │
│                                                              │
│  J1 JSN-SR04T (edge)          U2 E22-900M30S ── J6 SMA       │
│  J2 MS5837 10m cable (edge)   (SPI, short traces)   (RF edge)│
│  Q1/Q2 VEXT gate near U1 GPIO15                              │
│  J4 debug/programming header (edge, USB-C side)              │
└──────────────────────────────────────────────────────────────┘
```
*(Conceptual only — the engineer owns the final placement; constraints below are binding.)*

## 2. Binding placement constraints

| # | Constraint | Source |
|---|---|---|
| P1 | U2 (E22-900M30S) and J6 (SMA) on the **same edge**, RF path shortest; antenna keepout clear | `03_pcb_block_diagram.md`; `V1_PCB_REQUIREMENTS.md` ANT-1/2 |
| P2 | RF group (U2, J6, TVS2) separated from SPI, I2C, and panel leads | `V1_PCB_REQUIREMENTS.md` ANT-3 |
| P3 | U4 (CN3152) + SS34/TVS at the panel connector edge (ESD entry) | `V1_PCB_REQUIREMENTS.md` PWR-3 |
| P4 | U3 (TPS61023) with the 4.7 µH inductor per datasheet layout; switch node compact | `V1_PCB_REQUIREMENTS.md` PWR-2 |
| P5 | Q1/Q2 VEXT gate adjacent to U1 GPIO15; keep gate trace short | `V1_PCB_REQUIREMENTS.md` PWR-4 |
| P6 | Divider resistors near the MCU ADC pins; ratio routing exact | `V1_PCB_REQUIREMENTS.md` PWR-5/6 |
| P7 | BME280 on the always-on rail, away from heat sources (boost, radio) — it measures cabin air | `12_sensor_mounting.md` §4 |
| P8 | Probe connector (J2) at the edge with strain relief footprint; shield drain to GND | `V1_PCB_REQUIREMENTS.md` CON-2, WP-2 |
| P9 | USB-C (J3) at one edge; ESD + 500 mA PTC on VBUS; debug header beside it | `V1_PCB_REQUIREMENTS.md` CON-5, PRG-1, DBG-1 |
| P10 | Test points: 3V3, VBAT, VEXT, BAT_ADC, SOLAR_ADC, radio RST/BUSY/DIO1 — reachable with a probe | `V1_PCB_REQUIREMENTS.md` DBG-2 |
| P11 | 4× M3 mounting holes, clear of components and the board-edge margin | `11_mechanical_enclosure.md`; `V1_PCB_REQUIREMENTS.md` MEC-2 |

## 3. Unpopulated (V1.1) footprints

Route GPIO16/18/21/47/48 to a 2×4 header (J7) or test points even if unpopulated (`V1_PCB_REQUIREMENTS.md` MCU-5) — no-connect resistors not required.
