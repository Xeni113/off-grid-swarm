# 02 — Bill of Materials (Complete) — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/02_bill_of_materials.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] repo/build/datasheet · [INFERRED] derived · [PROPOSED] design choice · [UNKNOWN] no evidence
**Pricing basis:** 1-off hobby/evaluation pricing (India-accessible sources: LCSC, DigiKey, AliExpress, local fabricators). Volume pricing in `14_cost_optimization.md`.

**Totals: ≈ $85.50 / node (1-off) · ≈ $58 / node (100-off target).** Excludes carrier PCB assembly labor (see `13_manufacturing_plan.md`).

Every line carries: **Justification · Alternatives · Failure modes · Cost.**

---

## 1. Compute & radio

| # | Part | Qty | Unit $ | Justification | Alternatives | Failure modes |
|---|---|---|---|---|---|---|
| 1 | ESP32-S3-WROOM-1-N8 (8 MB flash) | 1 | 3.50 | Firmware builds for S3 [VERIFIED]; ~7 µA RTC deep-sleep [VERIFIED-search]; all HAL wake pins are RTC-GPIO; castellated module for carrier PCB | DevKitC-1 ($4.50, bench only — parasitic USB/LDO draw [UNKNOWN]); ESP32-C6 (new target); ESP32-P4 (no Arduino target) | Bond failure (cold solder — mitigated: SMT + AOI); flash corruption (mitigated: OTA not used in V1, verified hash at M0); ESD damage (mitigated: USB ESD, antenna TVS) |
| 2 | Carrier PCB 2-layer, ~60×40 mm + stencil | 1 | 3.00 | Roadmap Phase 2 requirement; integrates module, radio, charger, boost, protection on one board; ENIG finish for corrosion resistance | 4-layer ($+2, only if RF needs it — not expected at 865 MHz, short traces) | Copper corrosion (mitigated: ENIG + conformal coat); fab defect (mitigated: test jig, 100 % visual + electrical test) |
| 3 | SX1262 LoRa module 865–868 MHz (Waveshare / Ebyte E22-900M30S) | 1 | 6.00 | SX1262 = ~10 dB better sensitivity than SX1276, lower RX current, in repo BOM class; 865–867 MHz band variant for India (G12) | SX1276 RFM95 ($3, worse sensitivity); E22-900M30S (has +30 dBm PA — run at +22 dBm); LoRaWAN module (unneeded: private mesh) | Dead PA / RX deaf (mitigated: factory test + bench loopback, G5); frequency out of band (mitigated: config verify G12); antenna port ESD (mitigated: TVS) |
| 4 | SMA antenna 865–868 MHz, 3 dBi whip | 1 | 1.50 | Match to India band (repo BOM's 915 MHz is wrong for India, G12); vertical whip on mast | 915 MHz (non-compliant); PCB trace antenna (poor on buoy); 4 dBi collinear ($5, +2 dB) | Corroded SMA contact (mitigated: weather boot + dielectric grease); broken whip in debris (mitigated: mast height, 316 SS spring mount) |
| 5 | TVS pair — antenna line + panel line | 2 | 1.00 | Monsoon lightning surge on exposed lines; panel is the tallest conductive object on the buoy | Gas-discharge tube (overkill); none (rejected: monsoon risk) | TVS short (fails safe, kills radio — mitigated: verify at bring-up) |

---

## 2. Power & charging

| # | Part | Qty | Unit $ | Justification | Alternatives | Failure modes |
|---|---|---|---|---|---|---|
| 6 | LiFePO4 18650, 3.2 V, 3200 mAh | 2 | 10.00 | Firmware curve 3.40/2.80 V matches LiFePO4 exactly [VERIFIED]; CN3152 charger tuned to it [VERIFIED BOM]; no thermal runaway in hot hull; ~2000 cycles | Li-ion 18650 (new curve + charger, thermal risk >60 °C); NiMH (density); 1-cell (123-day reserve — too thin for 6 months) | Cell imbalance (parallel pack self-balances; check at M2); deep discharge (mitigated: firmware cutoff G9 + PCM); internal short (mitigated: PCM + fuse) |
| 7 | Battery PCM (2.5 V UVP, overcurrent, short) + spot-weld tabs | 1 | 1.00 | Last-resort hardware protection below the 2.8 V firmware cutoff; required for unattended LiFePO4 | None (rejected: unprotected pack unsafe unattended) | PCM latch-off (node dead until service — acceptable, beats cell death); PCM failure (mitigated: M0 test) |
| 8 | Inline 3 A blade/PTC fuse (battery → boost) | 1 | 0.50 | Second layer against short on 3.3 V rail / probe branch fault | None | Fatigue in vibration (PTC preferred over blade) |
| 9 | TPS61023 boost 3.3 V (PFM) + passives | 1 | 1.50 | Only regulator that keeps sleep ≤ 30 µA (PFM Iq ≈ 2 µA [INFERRED]); 2.8–3.4 V in → 3.3 V out | MT3608 (rejected: ~mA Iq); LDO (rejected: cannot regulate below 3.3 V); buck-boost (TPS63000, $3 — overkill) | Inductor saturation (mitigated: spec I_sat ≥ 1 A); PFM burst noise on radio (mitigated: LC on radio rail, bench check); UVLO premature shutdown (mitigated: set UVLO < 2.5 V) |
| 10 | CN3152 LiFePO4 solar charger board | 1 | 1.50 | LiFePO4-tuned, 3.65 V termination, 4.4–6 V input (6 V panel), in repo BOM; PROG → ~400 mA | CN3791 MPPT ($2.50, +1.4× harvest, upgrade path); CN3065 (same class) | Input over-voltage from cold Voc (mitigated: 6.8 V clamp, §08); PROG solder fault → 0 or max current (mitigated: bench verify); thermal derate in hot hull (benign: charge current just drops) |
| 11 | Solar panel 6 V / 2 W monocrystalline, PET marine laminate | 1 | 5.00 | Open-water insolation: 8–30× daily load (§05); PET laminate survives UV/rain; 6 V Voc fits charger | 3 W ($7, shaded sites); 9 V + CN3791 (bigger cost/complexity); glass panel (rejected: cracks on buoy, water in cells) | Micro-crack (mitigated: PET laminate, foam backer); dirt/guano shading (mitigated: tilt self-cleans, 200-day reserve); connector corrosion (mitigated: greased gland splice) |
| 12 | DMG2305 P-MOSFET high-side + gate resistors (Vext) | 1 | 0.25 | Repo BOM; gates sensor rail off in sleep; polarity HIGH=ON (G6) | AO3401 (equivalent); load switch IC (TPS22918, $0.80 — overkill) | Gate threshold/ESD (mitigated: gate resistors, bench verify polarity G6); SOA at 500 mA (fine, derated) |
| 13 | 1 MΩ ADC divider set (battery/solar) + 100 Ω I2C series + misc R/C | 1 | 2.00 | 1 MΩ cuts divider leakage from ~16 µA to ~1.7 µA [INFERRED]; I2C series + TVS for 10 m probe cable | 100 kΩ (repo default — 10× more sleep leakage, rejected for 6-month budget) | Divider drift (1 % tolerance fine for stage %); ESD on long cable (mitigated: series R + TVS) |
| 14 | SS34 Schottky (panel block) + 6.8 V TVS clamp | 1 | 0.50 | Prevents night reverse-drain through charger; clamps cold-morning Voc (~7.2 V) into CN3152 safe range | Ideal-diode controller ($1.5, −0.3 V extra headroom — only if charger efficiency becomes critical) | Schottky leak at temp (µA-class, negligible); clamp short (fails safe, no charging) |

---

## 3. Sensors

| # | Part | Qty | Unit $ | Justification | Alternatives | Failure modes |
|---|---|---|---|---|---|---|
| 15 | MS5837-30BA01 probe (gel-filled, I2C) + epoxy pot + 10 m shielded cable | 1 | 7.00 | **Primary stage sensor.** Absolute pressure at riverbed = absolute stage; gel-filled = no open port to foul; 30 bar never saturates; ~1.25 mA/8 ms per sample [INFERRED]; I2C 0x76 | 4–20 mA submersible transmitter ($15–25, robust over >10 m cable, needs ADC); MS5837-02BA (10 m gauge — saturates on deep channels); radar ($$$, not on a buoy) | Cable chafe/silt (mitigated: lashed to mooring, strain relief, PTC); I2C integrity over 10 m (mitigated: 100 kHz, 2.2 kΩ pull-ups, bench test); silt burial (mitigated: 20–30 cm standoff); epoxy pot leak (mitigated: marine-grade 2-part, pressure test) |
| 16 | JSN-SR04T-2.0 waterproof ultrasonic | 1 | 4.00 | **Freeboard + overtopping/wave health.** Repo BOM + existing driver; 3.0–5.5 V runs at 3.3 V; transducer down through deck | None in class (only waterproof ultrasonic in BOM); pressure-only (loses overtopping/wave alarm) | Echo level-shift if 5 V variant (mitigated: verify, add divider — open item [UNKNOWN]); debris fouling transducer (mitigated: angled bracket, periodic check M1); false "dry" on failure (mitigated: G4 error flags) |
| 17 | MPU6050 IMU (I2C 0x68) | 1 | 2.50 | Tilt alarm (existing firmware: >30° = capsized/dislodged); wave-motion amplitude; mooring-failure detection | LSM6DS3TR-C ($1.5, drop-in I2C, needs driver change) | I2C hang (mitigated: watchdog G7, power-cycle Vext); drift/offset (mitigated: field-zero tilt at M0) |
| 18 | BME280 baro + RH + temp (I2C 0x77, SDO→3V3) | 1 | 2.00 | **Barometric reference required for stage math** (absolute→gauge); RH = early ingress warning; ~3 µA sample / ~0.1–1 µA sleep | BMP280 ($1, no RH — loses ingress warning); MS5611 ($3, no RH); SHT40 (no baro) | Address conflict (mitigated: SDO strapping, §04 of architecture doc); RH sensor drift (benign: trend only) |

---

## 4. Enclosure, mechanical & mooring

| # | Part | Qty | Unit $ | Justification | Alternatives | Failure modes |
|---|---|---|---|---|---|---|
| 19 | IP68 junction box 150×100×70 | 1 | 3.50 | Repo BOM; deck-mounted, glands-down, shaded by panel; IP68 ≥ 1 m continuous immersion | IP67 box (cheaper, less margin — rejected); custom fiberglass enclosure ($$$) | Gasket fatigue (mitigated: double gasket, torque spec, vent reduces pressure swing); UV embrittlement (mitigated: shaded by panel) |
| 20 | PG9/PG7 nylon glands (solar, probe, antenna) | 3 | 0.75 | Repo BOM ×2 + antenna [PROPOSED]; glands-down mounting sheds water | Brass glands (corrode, rejected); marine panel-mount connectors ($$, optional upgrade) | Overtorque crack (mitigated: torque spec M0); cable-OD mismatch (mitigated: spec exact OD, test) |
| 21 | Gore pressure-equalization vent (IP68) | 1 | 3.00 | Thermal cycling (10–60 °C diurnal) creates ~70 mbar ΔP that would suck water past seals; membrane equalizes and blocks water | None practical (sealed box breathes through leaks — bad); desiccant alone (does not stop ΔP) | Membrane clog (mitigated: shaded, above deck); vent leak (mitigated: factory test) |
| 22 | Desiccant packs (10 g silica) | 2 | 0.50 | Absorbs residual humidity between service visits | None | Saturation (mitigated: BME280 RH trend + M0/M2 refresh) |
| 23 | Conformal coating (silicone, 25–50 µm) | 1 | 1.00 | Condensation resistance on PCB; silicone grade for moisture + reworkability | Acrylic (cheaper, less moisture); parylene ($$$, best — optional) | Coating voids (mitigated: UV-cure inspection); connector contamination (mitigated: masked) |
| 24 | HDPE float body, ~300 mm Ø × 500 mm, foam-filled | 1 | 8.00 | Damage-tolerant (foam-filled = cannot sink), self-righting, locally fabricable (rotomold/drum) | Commercial marine buoy ($50–150); pontoon pipe float ($12, not self-righting) | Hull crack from debris (mitigated: HDPE impact-resistance, foam fill); UV degradation (mitigated: UV-stabilized HDPE) |
| 25 | Panel bracket + antenna mast (316 SS / anodized Al) + deck hardware | 1 | 3.00 | Panel tilt 15–20°, mast 1–1.5 m; 316 SS for freshwater corrosion | Mild steel (corrodes, rejected); plastic mast (flexes in wind) | Galvanic couple (mitigated: 316-only fasteners, isolators); weld failure (mitigated: local fabricator QC) |
| 26 | Mooring kit: 25–50 kg anchor, 2 m chain leader, 20 mm PP rope, swivel | 1 | 10.00 | Anchor holds probe datum fixed; chain leader survives silt abrasion; swivel stops line twist; scope ≥ 2.5× | Concrete block (site-cast, cheaper); taut-line (yanks anchor in surges — rejected); single rope (chafe — rejected) | Anchor drag in flood (mitigated: sizing per site survey, scope); rope chafe (mitigated: chain leader + sheath); twist (mitigated: swivel) |
| 27 | Zinc sacrificial anode (100 g) on chain leader | 1 | 2.00 | Protects chain + mooring hardware in freshwater galvanic couple; ~1 season life [INFERRED] | Magnesium anode (better in fresh water, but more reactive — zinc adequate + cheaper) | Passivation in clean fresh water (mitigated: zinc adequate for silt-laden Brahmaputra); consumed (mitigated: replace M2) |
| 28 | Wiring (tinned marine), USB-C port + ESD, connectors, sealant, strain relief, misc | 1 | 3.50 | Tinned wire + adhesive-lined heat-shrink + dielectric grease = corrosion control; USB-C for commissioning only | Soldered permanent cables (service harder) | Connector corrosion (mitigated: grease, gold contacts); USB port water entry (mitigated: plugged when deployed, inside box) |
| | **TOTAL per node (1-off)** | | **≈ $85.50** | See `14_cost_optimization.md` for volume curve | | |

---

## 5. Cost roll-up by subsystem

| Subsystem | Cost | Share | Notes |
|---|---|---|---|
| Compute & radio (#1–5) | $15.50 | 18 % | Module, PCB, radio, antenna, TVS |
| Power & charging (#6–14) | $17.25 | 20 % | Cells, charger, boost, panel, protection |
| Sensors (#15–18) | $15.50 | 18 % | Probe is the single largest sensor item |
| Enclosure & mechanical (#19–25) | $20.25 | 24 % | Float + deck + vent + coating |
| Mooring (#26–27) | $12.00 | 14 % | Anchor, chain, rope, anode |
| Wiring & misc (#28) | $3.50 | 4 % | — |
| **Total** | **≈ $85.50** | 100 % | Assembly labor excluded |

## 6. UNKNOWN / open items

- Measured currents (S3 module, TPS61023, real module RX) — pending G5/G9 bring-up.
- JSN-SR04T echo voltage (3.3 V vs 5 V variant) — level-shifter decision.
- I2C-over-10 m shielded cable integrity — bench test before field.
- Actual panel harvest under monsoon cloud — measured in G14 soak.
- Site-specific mooring (current, depth, debris) — survey at M0.
