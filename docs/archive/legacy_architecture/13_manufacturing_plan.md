# 13 — Manufacturing Plan — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/13_manufacturing_plan.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] repo/build · [INFERRED] derived · [PROPOSED] design choice

**Goal:** produce and qualify the V1 buoy nodes through defined phases with a quality gate at each — from breadboard bring-up to a 5-node pilot deployment.

---

## 1. Phase plan

### Phase A — Bench bring-up (2 weeks)
| Step | Detail | Gate |
|---|---|---|
| A1 | Fix ESP32 build (G1) + native tests | `pio run -e esp32s3-devkitc-1` green |
| A2 | 3× breadboard nodes: DevKitC-1 + SX1262 + sensors + bench PSU | All drivers meet real silicon (G5) |
| A3 | Vext polarity resolved (G6), sleep current measured (G9), probe + BME280 drivers (G16/G17) | Sleep ≤ 30 µA; I2C scan 3 addresses; 10 m probe cable test |
| A4 | LoRa range over open water (G14) | RSSI/SNR logged, spacing decided |

**Exit: bench nodes run 24 h unattended with real sensors; energy balance measured.**

### Phase B — Carrier PCB (3 weeks)
| Step | Detail | Gate |
|---|---|---|
| B1 | Schematic + layout (Rev A0, §03) — 2-layer, ENIG | DRC clean, review |
| B2 | Fab at JLCPCB/PCBWay (2–5 day turn, 5–10 boards) + stencil | Visual + electrical test |
| B3 | Assembly: hand (1-off) or JLCPCB SMT (≥ 10 qty) | First-pass yield ≥ 90 % |
| B4 | Test jig: power-on, 3.3 V check, I2C scan, RF loopback, sleep current, charge verify | All jig tests pass per node |

**Exit: 3 qualified carrier boards; firmware runs on custom PCB, not devkit.**

### Phase C — Buoy integration & soak (3–4 weeks)
| Step | Detail | Gate |
|---|---|---|
| C1 | Float fabrication (local), deck plate, panel bracket, mast, mooring kit | Trim: waterline 1/3, list < 3° |
| C2 | Full waterproofing (§09): glands, vent, desiccant, conformal coat | Dunk 2 h @ 1 m, pressure decay, 10× thermal cycle |
| C3 | Probe datum zero (M0 procedure, §12) | Stage agrees ±3 cm with staff gauge |
| C4 | **14-day soak** on battery + solar, telemetry intact | Energy balance positive; 0 reboots; battery % tracks ±5 pts |
| C5 | Alarm path staged water rise | Alarm reaches gateway < 30 s after threshold |

**Exit: 3-node buoy demo sustained ≥ 3 days with ≥ 1 staged flood event alarmed.**

### Phase D — Pilot build & deployment (4–6 weeks)
| Step | Detail | Gate |
|---|---|---|
| D1 | 5-node pilot build (repeat C1–C3) | All nodes pass C gates |
| D2 | Gateway + backhaul (G13) | Off-site visibility |
| D3 | Site survey (depth, current, debris, access) + regulatory (G15) | Mooring + anchor per site |
| D4 | M0 commissioning + deployment | Datum zero, seals, anodes verified |
| D5 | Season monitoring | Telemetry review cadence; M1 if accessible |

**Exit: 5 nodes through one monsoon, ≥ 95 % uptime, alarms reach monitoring team.**

---

## 2. Suppliers

| Item | Supplier | Notes |
|---|---|---|
| PCB fab | JLCPCB / PCBWay | 2-layer ENIG, ~$2–5/board @5–10 qty, 2–5 day turn |
| SMT assembly | JLCPCB (≥10 qty) or hand | SMT adds ~$10–15/node at low qty; hand OK for 5 nodes |
| Parts | LCSC / DigiKey / AliExpress | BOM in `02`; long-lead: probe, cells, vent — order first |
| Float + steel | Local Assam fabricator | HDPE rotomold/drum, 316 SS deck plate/bracket |
| Mooring | Local hardware | Chain, rope, anchor concrete (site-cast), zinc anode |

---

## 3. Test equipment & fixtures

| Fixture | Use | Cost class |
|---|---|---|
| Bench PSU (0–8 V) + DMM | Power-on, rails, dividers | $60 |
| µCurrent / power profiler | Sleep-current measurement (G9) | $80–250 |
| Second node + gateway (serial) | RF loopback, RSSI/SNR | in-build |
| I2C scanner + logic analyzer | Bus integrity, 10 m cable | $20 |
| Dunk tank / pressure rig | §09 seal verification | shop-made |
| Thermal chamber (or oven/fridge) | 10–60 °C cycling | shop-made |
| Spectrum analyzer (rented) | TX power/frequency verify | rental |

---

## 4. Quality gates & traceability

- **Per-node build sheet:** serial number, PCB batch, firmware hash, jig test results (I2C, sleep µA, RF, charge), seal test result, datum zero reading.
- **Field log:** deployment coordinates, staff-gauge datum, anchor details, M1/M2 inspection records (use `field-tests/test_log_template.md`).
- **Yield targets:** SMT first-pass ≥ 90 %; jig pass 100 % before soak; soak pass 100 % before field.

---

## 5. Timeline & cost (5-node pilot)

| Item | Weeks | Cost |
|---|---|---|
| Phase A bench | 2 | $300 (breadboard parts) |
| Phase B PCB (5 boards + SMT) | 3 | $150–250 |
| Phase C integration + soak | 3–4 | $50 (fixtures, consumables) |
| Phase D pilot build (5 nodes) | 4–6 | 5 × $85 ≈ $425 + mooring/site |
| Gateway (ESP32 + SX1262 + LTE/WiFi, G13) | — | $60–150 |
| **Total pilot** | **≈ 12–15 weeks to deploy** | **≈ $1,000–1,200 + logistics** |

Milestone mapping: Phase A ≈ roadmap Milestone A, Phase C ≈ Milestone B/C, Phase D ≈ Milestone D (pilot).

---

## 6. Risks & mitigations

| Risk | Mitigation |
|---|---|
| Long-lead parts (probe, cells, vent) | Order at project start (critical path) |
| Hand-assembly defects | Test jig catches; SMT above 10 qty |
| Float fabrication quality | Local QC + trim check at C1 |
| I2C-over-10 m failure | Bench test early (A3); fallback 4–20 mA transmitter (§12) |
| Monsoon arrival before deployment | Phase A–C parallelized with fab; M0 gate is date-driven, not milestone-driven |
