# BOM_FINAL — Purchase-Ready Bill of Materials

**Rev B0 · 2026-08-15 · Source of truth:** `docs/hardware/02_bill_of_materials.md` (full justification/alternatives/failure modes) + `firmware/include/hal_interface.h` (pin authority).
**This file is the ordering list.** Every line maps to a real supplier channel and a bench/factory verification step. If you order exactly this, one node assembles from parts in **≈ 6–8 h** (first unit, bench rig).

---

## 1. Quantities — build kit definition

| Kit | Qty | Contents |
|---|---|---|
| Node kit (field) | 3 | Full node A (below) × 3 |
| Gateway kit | 1 | Node A, minus probe/ultrasonic (radio + power only) |
| Bench rig | 1 | DevKitC-1 dev board, breadboard, USB-C cable, bench PSU, µCurrent/ammeter, multimeter |
| Spares | 10 % | Fuses, PTCs, TVS, glands, gaskets, connectors, tinned wire, heat-shrink |

**Ordering quantity:** 4× Node A hardware + 1 bench rig + spares. Detailed roll-up (per `PROCUREMENT_GUIDE.md` §5): 4 × $85.50 = **$342** + bench ≈ **$77** + 10 % spares ≈ **$35** → **≈ $454** base, ≈ **$484** with the V1.1 add-on kit (audit 2026-08-16: BOM_FINAL header aligned to the roll-up; see `docs/CONTRADICTION_REPORT.md` C8).

---

## 2. BOM_FINAL — Node A (base V1, 1-off pricing)

Columns: **#** (matches `02_bill_of_materials.md`) · part · qty · unit $ · total · supplier channel · verify-at.

| # | Part | Qty | Unit $ | Total | Supplier (India-accessible) | Verify |
|---|---|---|---|---|---|---|
| 1 | ESP32-S3-WROOM-1-N8 module (8 MB) | 1 | 3.50 | 3.50 | LCSC / DigiKey (ESP32-S3-WROOM-1-N8) | G5 flash+boot |
| 2 | Carrier PCB 2-layer ~60×40 mm ENIG + stencil | 1 | 3.00 | 3.00 | JLCPCB / PCBWay (ENIG, 2-layer) | G5 visual+AOI |
| 3 | SX1262 module 865–868 MHz (Waveshare/Ebyte E22-900M30S) | 1 | 6.00 | 6.00 | Waveshare / AliExpress / Ebyte store | G5 loopback |
| 4 | SMA antenna 865–868 MHz 3 dBi whip + pigtail | 1 | 1.50 | 1.50 | AliExpress / local RF shop | G5 RSSI |
| 5 | TVS pair (antenna line + panel line) | 2 | 0.50 | 1.00 | LCSC (SMBJ6.0A-class) | G5 continuity |
| 6 | LiFePO4 18650 3.2 V 3200 mAh | 2 | 10.00 | 20.00 | AliExpress (branded cell: EVE/Lishen), local battery shop | M0 voltage |
| 7 | Battery PCM (2.5 V UVP, OC, short) + spot-weld tabs | 1 | 1.00 | 1.00 | Battery supplier bundle | M0 test |
| 8 | Inline 3 A PTC fuse (battery → boost) | 1 | 0.50 | 0.50 | LCSC / DigiKey | G5 |
| 9 | TPS61023 boost 3.3 V PFM + passives (4.7 µH I_sat≥1 A, caps, FB div) | 1 | 1.50 | 1.50 | LCSC / DigiKey (TPS61023DRLR) | G5 rail |
| 10 | CN3152 LiFePO4 solar charger board | 1 | 1.50 | 1.50 | AliExpress (CN3152 module), LCSC | G5 charging |
| 11 | Solar panel 6 V / 2 W PET marine laminate | 1 | 5.00 | 5.00 | AliExpress / local solar shop | G14 harvest |
| 12 | DMG2305 P-MOSFET + 2N7002 N-MOS inverter + gate R (10 k/1 k) | 1 | 0.25 | 0.25 | LCSC | G5 polarity |
| 13 | ADC divider set: battery 100 k/100 k (or 1 M/1 M), solar 200 k/100 k (or 2 M/1 M) — **ratio must match firmware FSR: battery 6.2 V, solar 9.3 V**; 100 Ω I2C series; 2.2 kΩ I2C pull-ups; misc R/C | 1 | 2.00 | 2.00 | LCSC 1 % resistors | G5 ADC cal |
| 14 | SS34 Schottky (panel block) + 6.8 V TVS clamp | 1 | 0.50 | 0.50 | LCSC | G5 |
| 15 | MS5837-30BA01 probe (gel-filled, I2C 0x76) + epoxy pot + 10 m shielded cable | 1 | 7.00 | 7.00 | AliExpress / BlueRobotics (MS5837) | G5 I2C scan |
| 16 | JSN-SR04T-2.0 waterproof ultrasonic | 1 | 4.00 | 4.00 | AliExpress (JSN-SR04T-2.0, 3.0–5.5 V variant) | G5 echo level |
| 17 | MPU6050 IMU (I2C 0x68) | 1 | 2.50 | 2.50 | AliExpress / LCSC (GY-521) | G5 tilt |
| 18 | BME280 baro/RH/temp (I2C 0x77, SDO→3V3) | 1 | 2.00 | 2.00 | AliExpress / LCSC (BME280 breakout) | G5 I2C scan |

> ✅ **RESOLVED 2026-08-17 — firmware drivers landed (G16/G17):** rows **#15 (MS5837-30BA01)** and **#18 (BME280)** now have in-tree drivers (`firmware/src/drivers/ms5837.*`, `bme280.*`) with native tests (27/27) and the ESP32 build green. The P1-1 purchase gate is **lifted**; both rows are purchaseable (`docs/FINAL_PROCUREMENT_PACKAGE.md`). The telemetry payload carries `stage` / `baro` / `rh` (see `docs/TELEMETRY_TRACEABILITY_MATRIX.md`).
| 19 | IP68 junction box 150×100×70 | 1 | 3.50 | 3.50 | AliExpress / local electrical shop | M0 water test |
| 20 | PG9/PG7 nylon glands (solar, probe, antenna) | 3 | 0.75 | 2.25 | AliExpress / local | M0 torque |
| 21 | Gore IP68 pressure-equalization vent | 1 | 3.00 | 3.00 | AliExpress (Gore-style M12 vent) | M0 water test |
| 22 | Desiccant packs 10 g silica | 2 | 0.25 | 0.50 | AliExpress / local | M0 |
| 23 | Conformal coating silicone 25–50 µm | 1 | 1.00 | 1.00 | MG Chemicals / AliExpress | M0 cure |
| 24 | HDPE float body 300 mm Ø × 500 mm foam-filled | 1 | 8.00 | 8.00 | Local fabricator (rotomold/drum) | M0 flotation |
| 25 | Panel bracket + antenna mast (316 SS / anodized Al) + deck hardware | 1 | 3.00 | 3.00 | Local fabricator | M0 fit |
| 26 | Mooring kit: 25–50 kg anchor, 2 m chain leader, 20 mm PP rope, swivel | 1 | 10.00 | 10.00 | Local marine shop | M0 water trial |
| 27 | Zinc sacrificial anode 100 g | 1 | 2.00 | 2.00 | Local marine shop | M0 |
| 28 | Wiring (tinned marine), USB-C port + ESD, connectors, sealant, strain relief, misc | 1 | 3.50 | 3.50 | Local + LCSC | M0 |
| | **Node A total** | | | **≈ $85.50** | | |

---

## 3. Bench rig list (one-time, shared across the project)

| Item | Qty | Est. $ | Purpose |
|---|---|---|---|
| ESP32-S3 DevKitC-1 dev board | 1 | 4.50 | Fast bring-up before carrier PCB |
| Breadboard + jumper wire kit | 1 | 5.00 | Prototyping |
| Bench PSU 0–6 V, 1 A, current-limited | 1 | 25.00 | First power-on, sleep-current source |
| µCurrent / low-range ammeter (µA resolution) | 1 | 30.00 | **The 30 µA sleep measurement** |
| Multimeter (handheld) | 1 | 10.00 | Voltages, continuity |
| USB-C data cable | 2 | 2.00 | Provisioning |
| Second node radio for 2-node link test | 1 | (from kit) | Radio validation |

---

## 4. V1.1 asset-protection add-on kit (optional, +$7.50/node)

Firmware support already ships (`firmware/src/asset_protection/`); hardware does not exist in V1. Order with the base kit to avoid a second procurement round.

| Part | Qty | Unit $ | HAL pin | Notes |
|---|---|---|---|---|
| Reed/microswitch (enclosure lid) | 1 | 0.50 | GPIO16 (INPUT_PULLUP, LOW=closed) | Mount on lid lip |
| Recovery LED (high-brightness) + resistor | 1 | 0.20 | GPIO18 | Beacon strobe |
| Active buzzer 3.3 V via N-MOS | 1 | 0.80 | GPIO21 | Beacon audible |
| GPS module (NEO-6M / ATGM336H class) | 1 | 6.00 | GPIO47/48 (UART1) | NMEA @ 9600 |
| **Add-on total** | | | **+$7.50** | See `ASSET_PROTECTION_THREAT_MODEL.md` |

---

## 5. Verification map (every line accounted for)

| Milestone | What it proves | From this BOM |
|---|---|---|
| G5 bench | Boot, rails, I2C addresses, radio loopback, echo level, ADC cal | #1–18, #28 |
| M0 water test | Enclosure IP68, glands, vent, flotation, mooring | #19–27 |
| G14 soak | Panel harvest, battery endurance, delivery ratio | #6, #9, #11 |
| M1/M2 service | Anode, desiccant, gaskets, cable chafe | #21, #22, #27 |

**Ordering rule:** never substitute the divider *ratio*, the I2C addresses, or the Vext polarity circuit — those are firmware-locked. Everything else has a documented alternative in `02_bill_of_materials.md`.
