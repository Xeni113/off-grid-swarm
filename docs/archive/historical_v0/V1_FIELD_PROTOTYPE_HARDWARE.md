# V1 Field Prototype — Hardware Architecture

> **POLE-PROTOTYPE SNAPSHOT (2026-08-15) — AUDITED 2026-08-16.** This is the pole-mounted prototype variant; the buoy variant is `docs/V1_HARDWARE_ARCHITECTURE.md`. Line items citing `config_manager.cpp:18` (915 MHz) are outdated — the firmware default is now 865.5 MHz (G12 resolved). The power chain (boost, charger, Vext) is reused by the buoy design.

**Target:** Solar-powered, LoRa-mesh, ESP32-based flood sensor node for Assam villages; 6-month unattended monsoon deployment.
**Ground truth:** `docs/REPOSITORY_TRUTH_REPORT.md`, `docs/HARDWARE_SOFTWARE_GAP_ANALYSIS.md`, `docs/DEPLOYMENT_ROADMAP.md` (all read-only audits with live-build evidence).
**Tags:** [VERIFIED] repository/build-confirmed · [INFERRED] derived from datasheets/typical practice · [PROPOSED] a design choice made here · [UNKNOWN] no evidence available.
**Constraint:** every design choice is compatible with the firmware that exists; where firmware must change, the exact gap (G-item from the deployment roadmap) is named.

---

## 1. Design inputs (from the repository)

| Input | Value | Source |
|---|---|---|
| Firmware pin map (13 pins, ESP32-S3) | `hal_interface.h:14-27`; matches `hardware/archive/README_V0.md` §2 | [VERIFIED] |
| Battery chemistry assumed by firmware | LiFePO4, 3.40 V = 100% / 2.80 V = 0% (`power_manager.cpp:58-71`) | [VERIFIED] |
| Solar/battery ADC dividers assumed | 100k/100k → 6.2 V FSR; 200k/100k → 9.3 V FSR (`power_manager.h:15-16`) | [VERIFIED] (undocumented in hardware dir) |
| Vext rail (MOSFET-switched, GPIO 15) | For JSN-SR04T + MPU6050 (`hardware/archive/README_V0.md` §2.2-2.3) | [VERIFIED] — polarity currently inverted vs doc (G6) |
| Sensor mounting height | 3000 mm (`telemetry_manager.cpp:52`) | [VERIFIED] |
| Radio band default | 915 MHz (`config_manager.cpp:18`); India LoRa band 865–867 MHz (G12) | [VERIFIED / INFERRED] |
| BOM baseline | ~$33.75/node (`hardware/archive/bill_of_materials_V0.md`) | [VERIFIED] |

## 2. Design decisions — summary

| Decision | Choice | Rationale | Status |
|---|---|---|---|
| Battery chemistry | **LiFePO4 18650** | Firmware curve + CN3152 charger already tuned to it; thermal stability for hot enclosures; ~2000-cycle life | [VERIFIED-compatible, PROPOSED] |
| Power topology | **Boost to 3.3 V (single rail)**, battery-direct 2.8–3.4 V | 3.2 V cell cannot regulate through a 3.3 V LDO (documented path likely non-functional — `HARDWARE_SOFTWARE_GAP_ANALYSIS.md` §5.3) | [PROPOSED] |
| Solar charge | **CN3152** (in repo BOM) | LiFePO4-tuned, 4.4–6 V input, solar MPPT-ish, termination 3.65 V | [VERIFIED BOM] |
| Panel | **6 V / 2 W** (repo BOM); 3 W optional upgrade | Monsoon insolation: sizing in §6 | [VERIFIED BOM / PROPOSED] |
| Cell count | **2 × 18650 in parallel** (6400 mAh) | ≥ 3× the zero-solar reserve needed in worst monsoon cloud weeks | [PROPOSED] |
| Sleep strategy | **Deep sleep between 5-min cycles** (G10) + SX1262 commanded to sleep | Required for the 6-month target; quantified in §5 | [PROPOSED — firmware gap G10] |
| Sleep current target | **≤ 30 µA** (S3 ~7 µA + radio ~1 µA + boost ~2 µA + divider leakage) | Roadmap's < 20 µA is achievable only with 1 MΩ dividers and a PFM boost; design targets 30 µA with margin | [INFERRED / PROPOSED] |
| Enclosure | **IP68 junction box + Gore vent + desiccant + conformal coat** | Thermal cycling in Assam monsoon causes internal condensation; vent equalizes pressure | [PROPOSED] |
| Band for V1 field | **865–867 MHz** (India), antenna change required | 915 MHz default is likely non-compliant (G12) | [INFERRED / PROPOSED] |

## 3. System block diagram (V1)

```
           6V/2W Solar Panel (tilted ~20-25°, facing south)
                      │
                      ▼
              ┌───────────────┐        ┌─────────────────────┐
              │ CN3152 charger│◄──────┤ LiFePO4 18650 ×2     │
              │ (MPPT, 3.65V) │        │ (parallel, 3.2V nom) │
              └──────┬────────┘        └──────────┬──────────┘
                     │ (charge path)              │ (2.8-3.4V cell)
                     ▼                            ▼
              ┌───────────────────────────────────────────────┐
              │        Boost 3.3V (TPS61023, PFM)             │
              │        single 3.3V rail — everything          │
              └───────┬──────────────────────┬────────────────┘
                      │ always-on 3.3V       │ GPIO15 (Vext gate, G6)
                      ▼                      ▼
        ┌───────────────────────┐   ┌─────────────────────────┐
        │ ESP32-S3 (DevKitC-1,  │   │  JSN-SR04T + MPU6050    │
        │  powered at 3.3V pin) │   │  (switched rail, off in  │
        │  + SX1262 LoRa (SPI)  │   │  sleep)                 │
        └───────────────────────┘   └─────────────────────────┘
                      │
                      ▼
        Antenna: 865-867MHz (G12) → IP68 enclosure, Gore vent,
        PG7 glands; pole mount at ≥3m (matches 3000mm sensor height)
```

**Power-path principle:** one 3.3 V rail; the radio is on the always-on rail but must be **commanded to sleep by firmware** (RadioLib `sleep()`) — the repo never does this today (G10). The Vext rail powers only sensors and is off during sleep.

## 4. Component-level BOM (V1)

| # | Part | Qty | Unit $ | Notes / status |
|---|---|---|---|---|
| 1 | ESP32-S3 DevKitC-1 | 1 | 4.50 | [VERIFIED BOM] — board regulator UNKNOWN; powered at 3.3 V pin in V1 |
| 2 | SX1262 LoRa module (E22-900M30S / Waveshare) | 1 | 6.00 | [VERIFIED BOM] — **band variant must be 868 MHz for India (G12)** |
| 3 | JSN-SR04T-2.0 ultrasonic | 1 | 4.00 | [VERIFIED BOM] — 3.0–5.5 V, runs at 3.3 V; echo level-shift UNKNOWN |
| 4 | MPU6050 | 1 | 2.50 | [VERIFIED BOM] |
| 5 | LiFePO4 18650 (3.2 V, 3200 mAh) | 2 | 10.00 | [VERIFIED BOM ×1] — parallel pair [PROPOSED] |
| 6 | Solar panel 6 V / 2 W | 1 | 4.00 | [VERIFIED BOM] — 3 W optional upgrade [PROPOSED] |
| 7 | CN3152 charger board | 1 | 1.50 | [VERIFIED BOM] |
| 8 | Boost converter 3.3 V (TPS61023) | 1 | 1.50 | [PROPOSED] — PFM for µA-level sleep quiescent; avoid MT3608 (no PFM, ~mA quiescent) |
| 9 | DMG2305 P-MOSFET + gate resistors | 1 | 0.25 | [VERIFIED BOM] — polarity per G6 |
| 10 | Resistors/caps incl. 1 MΩ divider set | 1 | 0.50 | [VERIFIED BOM] — 1 MΩ dividers [PROPOSED] to cut sleep leakage |
| 11 | TVS diodes (antenna line + panel line) | 2 | 1.00 | [PROPOSED] — lightning surge on exposed lines |
| 12 | IP68 junction box 150×100×70 | 1 | 3.50 | [VERIFIED BOM] |
| 13 | PG7 cable glands | 3 | 0.75 | [VERIFIED BOM ×2] — +1 for antenna [PROPOSED] |
| 14 | Gore pressure-equalization vent (IP68) | 1 | 3.00 | [PROPOSED] — monsoon thermal cycling |
| 15 | Desiccant pack | 2 | 0.50 | [PROPOSED] |
| 16 | Conformal coating (PCB) | 1 | 1.00 | [PROPOSED] |
| 17 | SMA antenna 865–868 MHz | 1 | 1.50 | [VERIFIED BOM 915 MHz — **replace**, G12] |
| 18 | Mounting: steel pole section + U-bolts / tree straps | 1 | 5.00 | [PROPOSED] |
| 19 | Wiring, connectors, solar bracket, misc | 1 | 3.00 | [PROPOSED] |
| | **Total per node** | | **≈ $54.50** | baseline $33.75 [VERIFIED] + V1 additions [PROPOSED] |

## 5. Power budget

### 5.1 Per-device currents (design values)

| Device / state | Current | Source |
|---|---|---|
| ESP32-S3 deep sleep (RTC) | ~7 µA | [VERIFIED — Espressif datasheet via search]; real boards 10–30 µA [INFERRED] |
| ESP32-S3 active, WiFi off | ~35–55 mA | [INFERRED — typical] |
| SX1262 RX (chip) | 4.2–5.5 mA | [VERIFIED — datasheet]; module-level up to 11 mA [VERIFIED — Waveshare HAT spec] |
| SX1262 sleep | 0.6–2 µA | [VERIFIED — datasheet] |
| SX1262 TX +22 dBm (burst) | ~120 mA | [INFERRED — datasheet family] |
| JSN-SR04T active / off | ~5 mA / 0 (rail off) | [INFERRED typical / VERIFIED rail gating] |
| MPU6050 active / off | ~3.9 mA / 0 (rail off) | [INFERRED typical / VERIFIED rail gating] |
| Boost PFM quiescent | ~2 µA | [INFERRED — TPS61023-class] |
| ADC dividers (100k/100k @3.3 V) | ~16.5 µA | [INFERRED — Ohm's law]; 1 MΩ set → ~1.7 µA [PROPOSED] |

### 5.2 Mode R — repository behavior as-is (radio always RX, loop polling, rail never off)

| Consumer | Daily energy |
|---|---|
| S3 loop average ~25 mA × 24 h | ~600 mAh |
| SX1262 RX 5.5 mA × 24 h | ~132 mAh |
| Sensors on Vext ~9 mA × 24 h | ~215 mAh |
| **Total** | **~950 mAh/day → 3200 mAh cell ≈ 3.4 days** |

*This is why the 6-month target is impossible without deep sleep (G10) — the repository today would need a 2.9 kWh battery.*

### 5.3 Mode S — V1 target (deep sleep between 5-min cycles; G10)

Per cycle (300 s): sleep ~296 s @ 25 µA (S3 + radio + boost + 1 MΩ dividers) + awake ~4 s @ 70 mA avg (sensors on, read, TX burst, RX window 1% duty).

| Consumer | Daily energy |
|---|---|
| 288 cycles × (296 s × 25 µA) | ≈ 0.6 mAh |
| 288 cycles × (4 s × 70 mA) | ≈ 22.4 mAh |
| RX windows (1% duty: 100 ms/10 s) | ≈ 3 mAh |
| **Total** | **≈ 26 mAh/day → 6400 mAh (2 cells) ≈ 246 days zero-solar reserve; 1 cell ≈ 123 days** |

Design margin: even 10 consecutive zero-sun days draw only ~260 mAh — 5% of a 1-cell 3200 mAh pack.

### 5.4 Sensitivity notes

- Every mA of idle current multiplies battery/solar requirements linearly; the largest lever is the SX1262 (RX 5.5 mA vs sleep 1 µA — 5000×).
- The < 20 µA roadmap target requires 1 MΩ dividers, PFM boost, and a board with no parasitic LDO draw; V1 targets ≤ 30 µA [PROPOSED] and measures it (G9 bring-up) before freezing.

## 6. Solar and charging architecture

### 6.1 Insolation (Assam)

- Annual average < 4 kWh/m²/day [VERIFIED — IISc solar-potential study]; monsoon months (Jun–Sep) well below that [INFERRED].
- Design values: dry season 4–4.5 PSH · monsoon average 2.5–3 PSH · worst cloudy weeks 1–1.5 PSH [INFERRED — from the above + typical monsoon cloud cover].

### 6.2 Sizing

Harvest (6 V / 2 W panel, system efficiency 0.7 incl. CN3152 + boost + storage round-trip):

| Condition | Harvest | vs Mode S load (26 mAh) |
|---|---|---|
| 3 PSH (monsoon avg) | ~4.2 Wh ≈ 1270 mAh @3.3 V | **49×** |
| 1 PSH (worst cloud week) | ~1.4 Wh ≈ 424 mAh | **16×** |

**Verdict:** with Mode S, the repo's 6 V / 2 W panel is over-provisioned by ~15–50×; keep 2 W for margin and dirt/aging derating, or drop to 1 W to cut cost [PROPOSED]. With Mode R (no sleep), even 2 W fails in cloud weeks — deep sleep is the binding requirement, not panel size.

### 6.3 Charger

- CN3152: 4.4–6 V input (6 V panel Voc fits), LiFePO4 termination 3.65 V, charge current set by PROG resistor (~300 mA for a 2 W panel) [INFERRED — CN3152-class spec].
- Add Schottky blocking diode and TVS on the panel line [PROPOSED].
- Firmware coupling: `getSolarVoltage()`/`isCharging()` exist (`power_manager.cpp:73-91`) but are unwired (G13/roadmap gap); V1 firmware should log charge state, but it is **not required** for the node to operate.
- Firmware curve top (3.40 V = 100%) vs charger termination (3.65 V): reported % saturates early — acceptable; recalibrate in G9.

## 7. Battery chemistry selection

| Criterion | LiFePO4 18650 (chosen) | Li-ion 18650 | NiMH |
|---|---|---|---|
| Firmware compatibility | Curve 3.40/2.80 V matches exactly (`power_manager.cpp:58-71`) [VERIFIED] | Requires new curve + charger | Requires new curve + charger |
| Charger in BOM | CN3152 is LiFePO4-tuned [VERIFIED] | Different charger needed | Different charger needed |
| Thermal safety (hot enclosures) | Excellent — no thermal runaway | Risk at >60 °C enclosure temps | Good |
| Cycle life (6-month deployments, seasonal recharge) | ~2000 cycles | ~500 | ~500 |
| Energy density | Lower (needs 2 cells for margin) | Higher | Lowest |
| Voltage range | 2.8–3.4 V → needs boost (chosen topology) | 3.0–4.2 V → still needs buck/boost for 3.3 V | ~1.2 V — needs boost + more cells |

**Decision: 2 × LiFePO4 18650 in parallel** [PROPOSED]. The repository's firmware, charger, and BOM already converge on this chemistry; the only architectural consequence is the boost converter, which is required regardless (no 3.3 V cell exists).

## 8. Enclosure and mechanical

Assam monsoon reality: 2–4 m river-level swings, 90%+ humidity, 35–40 °C heat, torrential rain, rodents, theft risk.

| Requirement | Design | Status |
|---|---|---|
| Water ingress | IP68 junction box (BOM), PG7 glands ×3 (sensor, panel, antenna) | [VERIFIED BOM / PROPOSED] |
| Condensation from thermal cycling | Gore IP68 pressure-equalization vent + desiccant packs | [PROPOSED] |
| PCB moisture tolerance | Conformal coating | [PROPOSED] |
| Surge (lightning on long runs) | TVS on antenna and panel lines | [PROPOSED] |
| Sensor mounting | JSN-SR04T head on pole, transducer aimed at water; 3 m reference height matches firmware default (`telemetry_manager.cpp:52`) | [VERIFIED-compatible] |
| Enclosure placement | Pole ≥ 3 m above ground, above expected flood crest where possible | [PROPOSED] |
| Heat | LiFePO4 + low-power design; no active cooling needed | [INFERRED] |
| Theft/vandalism | Tamper-proof fasteners, high placement, village engagement | [PROPOSED] |

## 9. Failure mode analysis (FMEA)

| # | Failure mode | Likelihood | Impact | Mitigation (hardware/firmware) | Status |
|---|---|---|---|---|---|
| F1 | Enclosure ingress (gland seal failure) | Med | Node death | IP68 box, torque-spec glands, vent, desiccant; mount above flood crest | [PROPOSED] |
| F2 | Lightning/ESD surge on antenna or panel | Med (monsoon) | Radio/module damage | TVS on both lines; panel ground path | [PROPOSED] |
| F3 | Battery deep discharge | Med | Cell damage, permanent death | Firmware low-voltage cutoff acting on existing curve (G9); charger float keeps pack topped | [PROPOSED — firmware gap G9] |
| F4 | Sensor fails/debris fouling | High (rivers) | **Reads "no flood" — silent false negative** | Firmware sensor-error flags + use of `readSensors()` return (G4); periodic cleaning (M2/M3) | [VERIFIED gap G4] |
| F5 | Radio hangs / boot failure | Med | Silent brick | Watchdog + reboot-on-init-failure (G7) | [VERIFIED gap G7] |
| F6 | Vext rail wrong polarity (repo bug) | Certain | Sensors never powered / always on | Correct polarity (G6) before any build | [VERIFIED gap G6] |
| F7 | Condensation shorting PCB | Med | Intermittent failures | Vent + desiccant + conformal coat | [PROPOSED] |
| F8 | Cell aging/self-discharge over season | Low | Reduced reserve | 2-cell pack, capacity check at M3 | [PROPOSED] |
| F9 | Charger failure (CN3152 module) | Low | Battery-only operation | Battery sizing gives 120+ days reserve; telemetry of `isCharging` (G13) surfaces it | [PROPOSED] |
| F10 | Antenna/connector corrosion | Med | Range loss | Sealed connector, SMA weatherproof boot, antenna through gland | [PROPOSED] |

## 10. Maintenance requirements

| Event | When | Tasks | Interval |
|---|---|---|---|
| M0 Pre-monsoon commissioning | Before Jun | Full function check, seal check, desiccant refresh, battery balance, firmware update | Annual |
| M1 Mid-season health check | Jul–Aug | Visual check + telemetry review if gateway exists; clean sensor head; reseat glands | 1× (if accessible) |
| M2 Post-monsoon service | Oct | Clean sensor, replace desiccant, inspect corrosion/surge damage, battery capacity check | Annual |
| M3 Battery replacement | Every 2–3 seasons | Capacity test; swap cells | Every ~2 years |
| Remote health | Ongoing | Battery %, solar V, packet counters — **requires gateway + solar telemetry wiring (G13)**; until then, physical visits only | — |

Design intent: **zero scheduled maintenance during the 6-month monsoon window**; the 120–240 day zero-solar reserve makes a missed visit survivable.

## 11. Cost summary

| Item | Amount |
|---|---|
| Baseline node BOM (repo, 1 cell, 915 MHz) | ~$33.75 [VERIFIED] |
| V1 additions (2nd cell, boost, vent, desiccant, TVS, 868 MHz antenna, mounting, misc) | ~$20 [PROPOSED] |
| **V1 node total** | **~$54–55** |
| 3-node + 1-gateway field demo (critical path, `DEPLOYMENT_ROADMAP.md` §4) | ~$220 + gateway parts |
| 5-node pilot (roadmap Phase 3) | ~$275 + backhaul + logistics |

## 12. Firmware coupling (what must change in firmware for this hardware to work)

| Hardware element | Firmware requirement | Roadmap gap |
|---|---|---|
| Boost rail / battery 2.8–3.4 V | Low-voltage cutoff acting on existing curve | G9 |
| Vext MOSFET | Polarity corrected (HIGH=ON or doc corrected) | G6 |
| Sleep between cycles | `enterDeepSleep()` wired into state machine; SX1262 commanded to sleep and re-initialized on wake | G10 |
| Solar/charger | `getSolarVoltage()`/`isCharging()` logged (optional for operation) | G13 |
| 865–867 MHz radio | Frequency default change + antenna swap | G12 |
| ADC dividers (1 MΩ) | Calibration constants updated in `power_manager.h:15-16` | G9 |
| Sensor | Error flags; `readSensors()` return used | G4 |

**No hardware in this design requires firmware that does not exist or is not already scaffolded in the repository.**

## 13. Open items / UNKNOWN

- Exact ESP32-S3 DevKitC-1 regulator and its parasitic draw in sleep [UNKNOWN — board variant unspecified in repo].
- Real measured currents (S3 sleep, boost quiescent, module RX) — the budget uses datasheet/typical values [INFERRED] pending G9 bring-up measurements.
- Whether the specified JSN-SR04T echoes at 3.3 V or 5 V — level-shifter decision [UNKNOWN].
- Panel mounting geometry, pole/tree attachment, site flood crests [UNKNOWN — site-specific].
- Regulatory band confirmation and approvals for India [INFERRED — 865–867 MHz].
- Charger PROG resistor value and charge-current target [INFERRED — 300 mA].

## 14. Verdict

The V1 field prototype is **architecturally coherent with the existing repository**: it reuses the BOM (LiFePO4, CN3152, IP68 box, sensors, SX1262), stays on the verified 13-pin map and 3 m sensor height, and needs only one new board-level part class (a PFM boost converter) plus the documented firmware gaps (G4, G6, G7, G9, G10, G12). The single decisive number is in §5.3: with deep sleep wired, the 6 V/2 W panel + 3200 mAh LiFePO4 has 15–50× energy margin through the worst monsoon weeks; without it, the same hardware survives ~3.4 days. Deep sleep is not an optimization — it is the enabling requirement for the 6-month target.
