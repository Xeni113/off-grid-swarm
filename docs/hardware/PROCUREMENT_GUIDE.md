# PROCUREMENT_GUIDE — Ordering & Receiving

**Rev B0 · 2026-08-15 · Order list: `BOM_FINAL.md` · Budget: ≈ $380–420 (4 nodes + bench) · + $7.50/node for V1.1 add-on kit.**

Goal: **one ordering day, zero second-round surprises.** Order in two waves; wave 1 is the critical path.

---

## 1. Ordering order (wave 1 = long lead, place first)

| Wave | Items | Why first | Est. lead |
|---|---|---|---|
| **1** | Carrier PCB (JLCPCB/PCBWay) | Fab + shipping = longest lead | 10–15 d |
| 1 | SX1262 modules ×6 (3 nodes + 2 gateway + 1 spare) | Radio is the integration risk | 5–14 d |
| 1 | ESP32-S3-WROOM-1-N8 ×6 | Core MCU | 5–14 d |
| 1 | LiFePO4 cells + PCM + tabs ×8 (2/node + spares) | Longest cell lead, must be branded | 7–21 d |
| 1 | TPS61023, CN3152, DMG2305, 2N7002, SS34, TVS, PTCs, resistors/caps (LCSC one cart) | Passive/IC cart consolidates | 7–14 d |
| 1 | Solar panels 6 V / 2 W ×5 | Long lead, dual-source | 10–20 d |
| 1 | HDPE float bodies ×4 + mast/bracket hardware | Local fabricator, batch scheduling | 7–21 d |
| **2** | Sensors (MS5837 probe, JSN-SR04T, MPU6050, BME280) | Short lead, buy after board confirmed | 5–10 d |
| 2 | Enclosure, glands, vent, desiccant, conformal coat, wiring, connectors | Commodity | 5–10 d |
| 2 | Mooring kit + anode (local marine shop) | Local purchase, site-specific | 2–5 d |
| 2 | Bench rig (DevKitC-1, PSU, µCurrent, multimeter) | Immediate availability | 1–5 d |
| **V1.1** | Add-on kit (reed switch, LED, buzzer, GPS) | One extra cart | 5–10 d |

**Rule:** never let the carrier PCB, cells, or panels ride on the same supplier — dual-source those three (see §3).

---

## 2. Supplier channels (India-accessible)

| Channel | Use for | Notes |
|---|---|---|
| LCSC (Shenzhen) | All passives, ICs, MOSFETs, TVS, connectors | Consolidate **one** cart; 1 % resistors; ENIG-compatible parts |
| DigiKey / Mouser | ESP32-S3 module, TPS61023, SX1262 (official modules) | Guaranteed genuine; pricier; use when authenticity matters |
| JLCPCB / PCBWay | Carrier PCB + stencil | ENIG, 2-layer, 60×40 mm; order stencil for the same board |
| Waveshare / Ebyte official | SX1262 865–868 MHz module | Confirm the 865–867 MHz India-band variant (G12) |
| AliExpress | Sensors (MS5837, JSN-SR04T-2.0, GY-521, BME280), panels, glands, enclosure | Verify variant strings exactly (`-2.0` ultrasonic, `30BA` probe) |
| Local (Assam) | Float body fabrication, mast/bracket welding (316 SS), mooring, chain, anchor | Site survey first (current, depth, debris) |

---

## 3. Dual-sourcing / risk policy

| Item | Risk if single-sourced | Mitigation |
|---|---|---|
| Carrier PCB | Fab defect or delay stalls everything | Order from JLCPCB **and** PCBWay (2 boards each) — cost ≈ $12 total |
| LiFePO4 cells | Counterfeit/off-brand cells = fire/short risk | Branded only (EVE/Lishen); reject unbranded; test voltage + IR at receiving |
| Solar panel | Fragile in shipping (micro-cracks) | Order 5 for 4 builds; inspect under light for cracks at receiving |
| SX1262 | Dead radio is the #1 integration risk | 6 modules for 4 builds; factory-test claim + bench loopback at G5 |
| Enclosure/glands | IP rating is a field-survival claim | Buy 1 extra full set; do the M0 water test **before** deploying the rest |

---

## 4. Receiving inspection checklist (per shipment)

- [ ] Cell voltage 3.2–3.4 V each; internal resistance consistent across cells (≈ 30–80 mΩ); no swelling; PCM wired correctly
- [ ] Panel: no micro-cracks (bright-light inspection), Voc ≈ 6 V in sun, Isc ≈ 0.33 A at 2 W
- [ ] SX1262: part marking matches ordered variant; antenna connector present
- [ ] PCB: visual check (ENIG finish, no lifted pads, solder mask intact); stencil matches board
- [ ] Resistors: divider values verified by DMM (battery pair 1:1, solar pair 2:1) before populating
- [ ] I2C sensors: part numbers; BME280 SDO pad free to strap to 3V3
- [ ] Glands: cable-OD range printed on the part matches your cable OD
- [ ] Log everything in `field-tests/test_log_template.md` — receiving data feeds the bring-up record

---

## 5. Cost roll-up (order this to spend)

| Kit | Est. total |
|---|---|
| 4× Node A hardware (base BOM) | ≈ $342 |
| Bench rig (PSU, µCurrent, DevKitC-1, multimeter, cables) | ≈ $77 |
| Spares (10 %) | ≈ $35 |
| V1.1 add-on kit ×4 (optional) | ≈ $30 |
| **Total (base)** | **≈ $454** |
| **Total (with V1.1)** | **≈ $484** |

> Volume path exists: `14_cost_optimization.md` drops node cost $85.50 → $58 at 100 units. This procurement is the 4-unit pilot at 1-off prices — that is the honest cost of learning before scaling.
