# FINAL_PROCUREMENT_PACKAGE — Phase 6

**Date:** 2026-08-17 · **Author:** Principal Systems Engineer
**Basis:** `BOM_FINAL.md` (rows cited) · `HARDWARE_FREEZE_REVIEW.md` (frozen selections) · `PROCUREMENT_GATE_REVIEW.md` (gate logic) · MPN verification 2026-08-17 (web-verified where marked).
**MPN discipline:** every row carries manufacturer + part number. `[VERIFIED]` = MPN confirmed against distributor listings this session. `[CLASS]` = commodity item with **no repo-specific MPN** — a specific brand/MPN must be chosen at order time from the named supplier channel; inventing one would be fabrication.
**Gate note:** rows gated on P1-2 (carrier PCB) and P1-3 (HIL) are explicit; the **P1-1 firmware gate on MS5837/BME280 is lifted** (drivers landed — `SENSOR_IMPLEMENTATION_REPORT.md`).

---

## PURCHASE IMMEDIATELY (bench bring-up + long-lead frozen parts)

| Item | Mfr | Part number | Qty | Rationale |
|---|---|---|---|---|
| ESP32-S3 DevKitC-1 (N8) | Espressif | ESP32-S3-DevKitC-1-N8 [VERIFIED] | 1 | Bench MCU (`BOM_FINAL.md` §3) — needed for all bring-up |
| ESP32-S3-WROOM-1-N8 module | Espressif | ESP32-S3-WROOM-1-N8 [VERIFIED] | 4 | Frozen field MCU (row 1); long-lead — buy now, used after PCB |
| LoRa module | Ebyte | **E22-900M30S** [VERIFIED] | 2 | Frozen radio (row 3, C1 resolved); 1 bench + 1 spare |
| SMA whip 865–868 MHz 3 dBi + pigtail | class | 865–868 MHz SMA male 3 dBi [CLASS] | 2 | Row 4; matches E22 SMA + MESH_PROTOCOL band |
| Waterproof ultrasonic | class | JSN-SR04T-2.0 (3.0–5.5 V variant) [CLASS] | 2 | Row 16; driver `[TESTED]` |
| IMU breakout | class | GY-521 (MPU6050) [CLASS] | 2 | Row 17; driver `[TESTED]` |
| **Pressure probe chip** | TE Connectivity | **MS583730BA01-50** (MS5837-30BA01, gel) [VERIFIED] | 4 | Row 15 — **P1-1 gate lifted**; probe = chip + epoxy pot + 10 m shielded cable (assembly note) |
| Baro/RH/temp | Bosch | **BME280** (breakout, SDO→3V3) [VERIFIED] | 4 | Row 18 — **P1-1 gate lifted**; I2C 0x77 |
| LiFePO4 18650 3.2 V 3200 mAh | EVE / Lishen (branded) | 18650 LiFePO4 3200 mAh [CLASS] | 4 | Row 6; needed for the sleep-current measurement |
| Battery PCM (2.5 V UVP) + spot-weld tabs | class | LiFePO4 1S PCM 2.5 V [CLASS] | 2 | Row 7 |
| Inline fuse | class | 3 A PTC resettable fuse [CLASS] | 4 | Row 8 |
| Solar charger | Consonance | **CN3152** (module form per row 10) [VERIFIED-chip] | 2 | Row 10; LiFePO4 3.65 V termination |
| Boost converter | Texas Instruments | **TPS61023DRLR** [VERIFIED] | 4 | Row 9 (repo cites TPS61023DRLR) |
| VEXT P-FET | Diodes Inc | **DMG2305UX-7** [VERIFIED] | 4 | Row 12 |
| VEXT N-FET | Nexperia | **2N7002,215** [VERIFIED] | 4 | Row 12 inverter |
| Schottky (panel block) | Diodes Inc | **SS34-13-F** [VERIFIED] | 4 | Row 14 |
| TVS clamp (panel line) | Littelfuse | **SMBJ6.0A** [VERIFIED] | 4 | Row 14 / row 5 |
| Resistor kit (1 %, 100 k/200 k/1 M/2.2 k/100 Ω/10 k/1 k) | class | 1 % SMD 0603 kit [CLASS] | 1 | Row 13; ratios firmware-locked |
| Enclosure + seals | class | IP68 junction box 150×100×70, 3× PG9/PG7 glands, Gore-style M12 vent, 10 g desiccant, silicone conformal coat [CLASS] | 1 set | Rows 19–23; M0 water-test path is electronics-independent |
| Bench instruments | class | PSU 0–6 V 1 A, µCurrent (µA), multimeter, breadboard+wire, USB-C cables [CLASS] | 1 set | `V1_BENCH_PROTOTYPE_PLAN.md` — the P1-3 instruments |
| Fasteners, tinned marine wire, heat-shrink, connectors | class | M3 standoffs, tinned wire, adhesive heat-shrink [CLASS] | kit | Row 28 |

## PURCHASE AFTER VALIDATION

| Item | Mfr | Part number | Qty | Gate |
|---|---|---|---|---|
| **Carrier PCB + stencil** | JLCPCB/PCBWay | 2-layer ~60×40 ENIG (order after design exists) | 5 + stencil | **P1-2** — no schematic/Gerbers yet (`PCB_DESIGN_REPORT.md`); order only after `design_checklist.md` gates 1–5 |
| Remaining board passives (4.7 µH inductor I_sat ≥ 1 A, caps, 100 Ω series, 2.2 kΩ pull-ups, USB-C + ESD, TVS pair) | class | per TPS61023/BOM row 13 [CLASS] | per design | With the fab batch (single receiving inspection) |
| Field-quantity LoRa/antenna/modules | — | E22-900M30S, SMA whips | fleet − bench | **P1-3** — G5 radio loopback on the bench unit first |
| 6 V/2 W PET panel — fleet qty | class | 6 V / 2 W PET marine laminate [CLASS] | fleet | **P1-3** — G14 harvest soak on one panel first |

## OPTIONAL COMPONENTS (V1.1 add-on kit — order with the base kit if wanted)

| Item | Mfr | Part number | Qty | Rationale |
|---|---|---|---|---|
| GPS module | class | ATGM336H / NEO-6M-compatible NMEA @ 9600 [CLASS] | 1 | `BOM_FINAL.md` §4; driver ships; pins 47/48 |
| Enclosure reed/microswitch | class | SPST microswitch (lid) [CLASS] | 1 | GPIO16 |
| Recovery LED + resistor | class | high-brightness LED [CLASS] | 1 | GPIO18 |
| Active buzzer 3.3 V | class | 3.3 V active buzzer [CLASS] | 1 | GPIO21 via N-MOS |

---

## Roll-up (unchanged from BOM_FINAL §1)

Bench + 4× Node-A hardware + 10 % spares ≈ **$454**; + V1.1 add-on ≈ **$484**. The two formerly gated rows (#15 MS5837, #18 BME280, ≈ $9.00/node) are now **purchaseable** — the P1-1 gate lifted with the G16/G17 drivers. The only remaining purchase gate is the carrier PCB (P1-2) and the physical validation gates (P1-3), which gate *quantities and assembly*, not the bench path.
