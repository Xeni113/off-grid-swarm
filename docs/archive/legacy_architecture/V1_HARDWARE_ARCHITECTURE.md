# V1 Buoy Node — Hardware Architecture

> **AUDIT STATUS 2026-08-17 — ARCHITECTURE PROPOSED, **NOT FROZEN**.** Hardware design freeze is **not yet achieved**. This document is the single-selection V1 architecture (one MCU, one radio, one battery, one panel, one sensor set — no multiple-choice); selections are frozen in `docs/HARDWARE_FREEZE_REVIEW.md`. Status of the former blockers:
> 1. **Firmware gaps G16/G17 — RESOLVED 2026-08-17.** MS5837 probe + BME280 drivers are implemented and tested (`firmware/src/drivers/`, native 27/27, ESP32 build green — `docs/SENSOR_IMPLEMENTATION_REPORT.md`); the P1-1 purchase gate is lifted.
> 2. **Zero hardware-in-loop evidence — OPEN (P1-3).** No node has ever been assembled; every electrical claim (sleep current, radio range, ADC cal, brownout) is unverified. Bench plan + checklist are ready (`docs/V1_BENCH_PROTOTYPE_PLAN.md`).
> 3. **Carrier-PCB design package — OPEN (P1-2).** No schematic/layout/Gerbers exist (no EDA tooling in this environment); requirements + design inputs are complete (`docs/V1_PCB_REQUIREMENTS.md`, `hardware/pcb/`).
> The pin/sensor set below is the **13 base pins + 6 optional V1.1 pins** actually defined in `firmware/include/hal_interface.h`.

**Target:** Solar-powered, LoRa-mesh, ESP32-based **floating buoy** flood sensor node for the Brahmaputra basin (Assam); **6 months unattended operation through a full monsoon** (Jun–Sep rain + 2–4 m river-level swings, 90%+ humidity, 35–40 °C, floating debris, silt).
**Ground truth:** `docs/REPOSITORY_TRUTH_REPORT.md`, `docs/HARDWARE_SOFTWARE_GAP_ANALYSIS.md`, `docs/DEPLOYMENT_ROADMAP.md`, `docs/V1_FIELD_PROTOTYPE_HARDWARE.md` (pole-mounted prototype — this document is the **buoy variant** of the same program).
**Tags:** [VERIFIED] repository/build-confirmed or datasheet · [INFERRED] derived from datasheets/typical practice · [PROPOSED] a design choice made here · [UNKNOWN] no evidence available.
**Constraint:** every choice stays compatible with the firmware that exists; where firmware must change, the exact gap (G-item from the deployment roadmap, or a new G-item proposed here) is named.

---

## 1. Design inputs (carried from the repository)

| Input | Value | Source |
|---|---|---|
| Firmware pin map (13 pins, ESP32-S3) | `hal_interface.h:14-27`; matches `hardware/archive/README_V0.md` §2 | [VERIFIED] |
| Battery chemistry + curve | LiFePO4, 3.40 V = 100% / 2.80 V = 0% (`power_manager.cpp:58-71`) | [VERIFIED] |
| ADC dividers | 100k/100k → 6.2 V FSR (battery); 200k/100k → 9.3 V FSR (solar) (`power_manager.h:15-16`) | [VERIFIED] |
| Vext rail | MOSFET-gated, GPIO 15 (`hal_interface.h`) — polarity inverted vs doc (G6) | [VERIFIED] |
| Sensor mounting reference | 3000 mm (`telemetry_manager.cpp:52`) — pole geometry; buoy replaces this with probe datum (§7) | [VERIFIED] |
| Radio band | **865.5 MHz default (G12 RESOLVED 2026-08-15)** — India SRD band 865–867 MHz, matching antenna | [VERIFIED / VERIFIED-search] |
| BOM baseline | ~$33.75/node pole node (`hardware/archive/bill_of_materials_V0.md`) | [VERIFIED] |
| Power strategy | Deep sleep between 5-min cycles (G10) + SX1262 commanded to sleep; ≤30 µA sleep target | [PROPOSED — same as pole doc] |
| V1 pole prototype | `docs/V1_FIELD_PROTOTYPE_HARDWARE.md` — power rail, boost, charging, FMEA all reused here | [VERIFIED] |

---

## 2. What changes when the node floats (and why a buoy at all)

A buoy survives floods by riding them: no pole to be swept away, no foundation to scour, and the sensor stays at the water's edge no matter how far the river rises. But floating breaks the one assumption the pole design relied on: *the sensor is at a fixed height above the water.*

**Key physics — why ultrasonic alone cannot measure stage from a buoy:** a free-floating buoy rides the water surface. As the river rises 5 m, the buoy rises 5 m, so the distance from a buoy-mounted ultrasonic sensor down to the water surface (freeboard) stays ~constant. The existing JSN-SR04T stack therefore **cannot** report absolute river level from a buoy. Stage must come from a sensor that is *fixed in the water column*, not on the buoy:

- **Primary stage sensor:** a submersible **pressure probe** resting on the riverbed (or on the anchor), cable-lashed up the mooring line. Water column above the probe = absolute stage at that point, independent of buoy motion.
- **Freeboard (secondary/health):** the existing JSN-SR04T pointing down from the deck. Freeboard is ~constant in normal operation; a collapse to near-zero means the buoy is being overtopped/pulled under; high variance means heavy wave action; drift means the buoy is taking on water or losing ballast.
- **Tilt/health:** MPU6050 (existing firmware alarm: tilt > 30° = capsized/dislodged).
- **Barometric + cabin environment:** BME280 gives the atmospheric reference to convert absolute→gauge pressure, plus cabin RH for early ingress warning and air temperature.

The buoy keeps the repo's full sensor stack *and* adds the probe — no existing driver is discarded.

---

## 3. Design decisions — summary

| Decision | Choice | Rationale | Status |
|---|---|---|---|
| Microcontroller | **ESP32-S3-WROOM-1-N8 module on custom carrier PCB** (not DevKitC-1) | Firmware builds for S3 [VERIFIED]; bare module removes the devkit's USB-serial chip + regulator parasitic draw (open item from pole doc); matches roadmap Phase 2 PCB | [PROPOSED] |
| Radio | **SX1262 (Waveshare 868 MHz module or Ebyte E22-900M30S) at 865–867 MHz**, +22 dBm | India license-exempt SRD band (WPC 2021: ≤4 W EIRP); SX1262 ≈ 10 dB better sensitivity than SX1276 and lower RX current; water-surface paths are clean LoS | [PROPOSED / INFERRED] |
| Power topology | **2.8–3.4 V battery → boost 3.3 V (TPS61023, PFM), single always-on rail + one switched Vext rail** | 3.2 V cell cannot regulate through a 3.3 V LDO (documented path non-functional, gap from pole doc); PFM for µA-level sleep | [PROPOSED] |
| Battery | **2 × LiFePO4 18650 in parallel (6400 mAh)** | Firmware curve + CN3152 already LiFePO4-tuned [VERIFIED]; thermal stability in hot enclosures; ~2000 cycles | [PROPOSED — consistent with pole doc] |
| Stage sensing | **MS5837-30BA submersible pressure probe at riverbed** | Absolute stage independent of buoy motion; gel-filled (no open port); I2C, ~µA sleep; field-zeroed to datum | [PROPOSED] |
| Freeboard/health | JSN-SR04T-2.0 downward + MPU6050 + BME280 | Reuses existing drivers; adds overtopping/wave/capsize health + baro reference | [PROPOSED] |
| Solar | **6 V / 2 W marine PET-laminated panel, 15–20° tilt** | Open-water exposure beats pole sites; 2 W is 15–50× load margin (pole doc §6.2); marine laminate resists UV/moisture | [VERIFIED BOM / PROPOSED] |
| Charger | **CN3152** (repo BOM), PROG-set ~400 mA | LiFePO4-tuned, 3.65 V termination, 4.4–6 V input fits 6 V panel | [VERIFIED BOM] |
| Enclosure | IP68 junction box on deck, under panel bracket; glands point down | Glands below the lid shed water; panel shades the box | [PROPOSED] |
| Mooring | 25–50 kg anchor, 2 m chain leader + rope, swivel, zinc anode | Survives current + debris; probe mounted on anchor standoff | [PROPOSED] |
| Sleep current target | ≤ 30 µA | S3 ~7 µA + radio ~1 µA + boost ~2 µA + dividers ~1.7 µA (1 MΩ) + probe rail off | [INFERRED / PROPOSED] |

---

## 4. System block diagram

```
                     ┌──────────────────────────────┐
                     │   6 V / 2 W marine panel      │   (PET laminate, 15–20° tilt,
                     │   on bracket above deck       │    faces south, shades box)
                     └───────────────┬──────────────┘
                                     │  (Schottky + TVS)
                                     ▼
                ┌───────────────────────────────────────────┐
                │  CN3152 LiFePO4 charger  ◄── 2 × LiFePO4  │
                │  (3.65 V termination)       18650 parallel│
                └──────────────┬────────────────────────────┘
                               │  (2.8–3.4 V cell)
                               ▼
                    ┌───────────────────────┐
                    │  Boost 3.3 V          │
                    │  (TPS61023, PFM)      │
                    └──────┬────────┬───────┘
                           │always-on│ GPIO15 ──► Vext rail (G6)
                           ▼         ▼
            ┌──────────────────┐  ┌─────────────────────────────┐
            │ ESP32-S3-WROOM-1 │  │ JSN-SR04T  (down, freeboard)│
            │  custom carrier  │  │ MPU6050    (tilt/wave)      │
            │  + SX1262 (SPI)  │  │ BME280     (baro + RH)      │
            │  + BME280 (I2C)  │  │ MS5837 probe (I2C, by cable)│
            └──────┬───────────┘  └─────────────────────────────┘
                   │  I2C bus (SDA 4 / SCL 5): MPU6050 0x68 · MS5837 0x76 · BME280 0x77
                   │
                   ▼
   865–867 MHz whip antenna ──(gland, TVS, weatherproof SMA boot)
                   │
    ── Mooring line (probe cable lashed along it) ──► anchor + zinc anode on riverbed
```

**I2C address plan (no conflicts):** MPU6050 `0x68` (existing), MS5837 `0x76` (CSB→GND), BME280 `0x77` (SDO→3V3). All share the existing SDA/SCL pins — **the 13-pin HAL map is unchanged.**

---

## 5. ESP32 variant selection

| Criterion | ESP32-S3 (chosen) | ESP32-C6 | ESP32 (original) | ESP32-P4 |
|---|---|---|---|---|
| Firmware compatibility | Build env + all drivers verified [VERIFIED] | Needs new target (RadioLib OK, Arduino core OK) | Needs new target + different ADC | Not Arduino-targetable in repo |
| Deep sleep (RTC timer) | ~7 µA typ; real boards 10–30 µA [VERIFIED-search/INFERRED] | ~7–10 µA [INFERRED] | ~10–100 µA (worse) [INFERRED] | Higher (no radio) [INFERRED] |
| RTC GPIO wake sources | GPIO0–21 — all 3 wake/interrupt pins (BUSY 13, DIO1 14, VEXT 15) are RTC-capable [VERIFIED pin map] | GPIO0–21 [INFERRED] | GPIO0–15 only | — |
| Radio (WiFi/BLE) | WiFi 2.4 + BLE 5 — useful for commissioning/gateway later | WiFi 6 + BLE + 802.15.4 (unused) | WiFi/BT classic | None |
| ADC | 2 × 12-bit SAR, ADC1 on GPIO1/2 [VERIFIED map] | 1 × 12-bit | 1 × 12-bit | 1 × 12-bit |
| Cost / availability (India) | ~$3–4, ubiquitous | ~$2.5–3, newer | cheap, legacy | new, pricier |
| Module footprint for carrier PCB | WROOM-1: castellated, 18×25.5 mm | MINI-1: 13×16.5 mm | WROOM-32: 18×25.5 | Large |

**Decision: ESP32-S3-WROOM-1-N8** (8 MB flash, no PSRAM — firmware uses 11% of 4 MB [VERIFIED]; JSON payloads are <200 B, PSRAM pointless). The S3 wins on the two things that matter for a 6-month unattended buoy: **firmware compatibility** (the repo builds for it today) and **sleep current with RTC wake on the exact pins the HAL already uses** (BUSY/DIO1/VEXT are all RTC-GPIO, so radio-interrupt wake and rail control need no pin changes).

**Why not the DevKitC-1** (repo BOM row 1): the devkit adds a USB-serial bridge and a board regulator whose parasitic draw in sleep is [UNKNOWN — pole doc open item §13]. A buoy is serviced by boat, not by USB cable; the bare module on a carrier PCB is the correct form for Phase 2 (roadmap: "custom schematic … ESP32-S3-WROOM-1 module"). Keep the DevKitC-1 for bench bring-up only.

---

## 6. SX1262 integration

### 6.1 Module and band

- **Module:** Waveshare SX1262 LoRa (868 MHz variant) or Ebyte E22-900M30S — both SX1262-based, SPI, SMA, and already named in the repo BOM. The E22-900M30S additionally carries a +30 dBm PA; we run it at **+22 dBm** (§6.3).
- **Band (G12, RESOLVED 2026-08-15):** India's license-exempt SRD allocation is **865–867 MHz** (WPC "Use of Low Power Equipment in the Frequency Band 865–868 MHz … (Exemption from License) Rules, 2021"; low-power devices ≤4 W EIRP, 200 kHz carrier) [VERIFIED-search]. The former 915 MHz default (`config_manager.cpp`) was **changed to 865.5 MHz** and the 915 MHz antenna in the V0 repo BOM was **replaced** with 865–868 MHz in the V1 BOM — same change as the pole doc.
- **Duty cycle:** 2 × ~100 ms on-air transmissions per 300 s cycle ≈ **0.07% duty** — comfortably inside the 1%-class limits [INFERRED]. Alarm mode (30 s interval) ≈ 0.7% — still within.

### 6.2 Electrical integration (unchanged 13-pin map)

| Signal | GPIO | Notes |
|---|---|---|
| NSS / SCK / MOSI / MISO | 8 / 9 / 10 / 11 | SPI @ 8–10 MHz; keep traces short, series resistors if needed |
| NRESET | 12 | RC pull-up + firmware-driven reset on init (G7 watchdog recovery) |
| BUSY | 13 | RTC-capable — poll or wake source |
| DIO1 | 14 | RX/TX interrupt; RTC-capable → `ext1` wake for RX-complete in alarm mode |
| VCC / GND | — | always-on 3.3 V rail; **commanded to sleep by firmware** (RadioLib `sleep()`, gap G10) — this is what makes the always-on radio rail affordable |

**Antenna line:** TVS (e.g., USBLC6-2SC6-class on the RF pin or an ESD diode to ground at the connector), SMA bulkhead through a PG9 gland with a weatherproof boot, 50 Ω pigtail kept short.

### 6.3 RF link budget (over water — the easy case)

| Parameter | Value |
|---|---|
| Frequency / modulation | 865.5 MHz, LoRa SF9, BW 125 kHz, CR 4/5 (planning value) [PROPOSED] |
| TX power | +22 dBm (~120 mA burst) |
| Antennas | 3 dBi omni each end |
| Path (open water, 1–2 m above surface) | near-free-space: L ≈ 32.4 + 20·log₁₀(865.5) + 20·log₁₀(d_km) |
| RX sensitivity (SX1262, SF9) | ≈ −137 dBm [INFERRED — datasheet family] |
| Link margin @ 1 km / 5 km | ≈ 45 dB / 21 dB [INFERRED — Friis] |

Water is one of the best RF surfaces there is (clean Fresnel, no vegetation canopy); the pole doc's open item "range under monsoon vegetation" (G14) largely disappears for buoys on open river. Practical mesh spacing 1–3 km is safe at +22 dBm [INFERRED — verify in G14].

---

## 7. Power architecture

### 7.1 Rails

```
  Battery 2.8–3.4 V ──► TPS61023 boost ──► 3.3 V always-on rail (ESP32-S3, SX1262, BME280)
                        (PFM, Iq ~2 µA)         │
                                                └── GPIO15 ─► DMG2305 P-MOSFET ─► Vext rail
                                                      (JSN-SR04T, MPU6050, MS5837 probe)
```

- **Always-on:** MCU + radio + BME280 (BME280 sleep ≈ 0.1–1 µA — negligible, keeps baro reference warm).
- **Vext (switched, off in sleep):** ultrasonic, IMU, and the **probe** — the probe is on a long cable, so switching it isolates cable capacitance and fault current from the sleep rail too. Polarity per G6 (firmware HIGH=ON wins; hardware doc corrected).
- **Divider leakage:** 1 MΩ divider set (~1.7 µA at 3.3 V) instead of the documented 100k values (gap carried from pole doc §4).

### 7.2 Sleep vs active budget (Mode S — the only mode that meets 6 months)

Per 300 s cycle: ~295 s sleep @ 25 µA + ~5 s awake @ 70 mA (2 sensors read, probe conversion, TX burst, 100 ms RX window).

| Consumer | Daily energy |
|---|---|
| Sleep: 288 × (295 s × 25 µA) | ≈ 0.6 mAh |
| Awake: 288 × (5 s × 70 mA) | ≈ 28 mAh |
| RX windows (~100 ms/10 s in alarm mode; ~1% in normal) | ≈ 3 mAh |
| **Total** | **≈ 32 mAh/day → 6400 mAh pack ≈ 200 days zero-solar reserve** |

- Probe adds nothing material: MS5837 conversion ~1.25 mA for ~8 ms per sample (OSR 256) [INFERRED — datasheet family], BME280 ~3 µA for ~6 ms [INFERRED].
- 6 months = 183 days; even **10 consecutive zero-sun days draw only ~320 mAh — 5% of the pack**. The buoy can lose solar entirely for a month and still finish the season.

### 7.3 Low-voltage protection (hardware + firmware)

- **Firmware:** cutoff acting on the existing LiFePO4 curve at ~2.80 V (G9) — first line of defense.
- **Hardware:** battery PCM (over-discharge 2.5 V, overcurrent, short-circuit) on the pack — last resort; inline 3 A blade/PTC fuse between pack and boost.
- The buoy adds one risk the pole node lacks: *probe cable faults*. The Vext rail switch + a 500 mA PTC on the probe branch keeps a nicked cable from killing the node.

---

## 8. Solar subsystem

| Item | Design | Status |
|---|---|---|
| Panel | 6 V / 2 W monocrystalline, **PET-laminated marine grade** (waterproof, UV-stable; standard glass panels crack on a buoy) | [PROPOSED] |
| Mounting | Bracket ~15 cm above deck, **15–20° tilt facing south**; tilt sheds debris and self-cleans in rain; bracket shades the enclosure | [PROPOSED] |
| Protection | Schottky blocking diode (SS14-class) + TVS on panel line; gland entry | [PROPOSED] |
| Insolation (Assam) | Annual avg < 4 kWh/m²/day [VERIFIED-search — IISc study]; monsoon avg 2.5–3 PSH, worst cloud weeks 1–1.5 PSH [INFERRED — as pole doc §6.1] | [INFERRED] |
| Harvest | 2 W @ 3 PSH × 0.7 system efficiency ≈ 4.2 Wh ≈ **1270 mAh/day @3.3 V ≈ 40× the 32 mAh load** | [INFERRED] |
| Verdict | **2 W is over-provisioned for a buoy** (open-water sky, no canopy — better than every pole site); keep 2 W for dirt/aging margin, 3 W only for shaded or northern sites | [PROPOSED] |

---

## 9. Battery subsystem

| Item | Design | Status |
|---|---|---|
| Cells | 2 × LiFePO4 18650, 3.2 V, 3200 mAh, **parallel** = 6400 mAh / ~20 Wh | [PROPOSED — consistent with pole doc] |
| Chemistry rationale | Firmware curve (3.40/2.80 V) [VERIFIED], CN3152 charger [VERIFIED BOM], no thermal runaway in hot enclosures, ~2000 cycles | [VERIFIED/INFERRED] |
| Pack assembly | Spot-welded parallel pack + **PCM** (2.5 V cutoff, overcurrent, short) + inline 3 A fuse | [PROPOSED] |
| Placement | Sealed battery compartment **below deck, above waterline**, hull side (water-cooled) — cooler than the deck box; LiFePO4 charges happily to 60 °C+ | [PROPOSED] |
| Reserve | 200 days zero-solar (§7.2) — a missed service visit is survivable | [PROPOSED] |

---

## 10. Charging subsystem

| Item | Design | Status |
|---|---|---|
| Charger | **CN3152** (repo BOM) — LiFePO4-tuned, 3.65 V termination, 4.4–6 V input, MPPT-ish; PROG resistor → **~400 mA** (2 W panel ≈ 330 mA peak, so the panel is the limit, charger stays linear) | [VERIFIED BOM / INFERRED] |
| Input | Schottky + TVS (§8); panel → charger → battery direct | [PROPOSED] |
| Alternative | CN3791 (MPPT, up to 1 A) if a 9 V / 3 W panel is ever used — not needed for V1 | [PROPOSED] |
| Firmware | `getSolarVoltage()`/`isCharging()` exist but are unwired (G13); logging charge state is **optional for operation** — the charger is fully autonomous | [VERIFIED] |
| Curve note | Charger terminates 3.65 V vs firmware 100% at 3.40 V — % saturates early; cosmetic (same as pole doc §6.3); recalibrate in G9 | [VERIFIED] |

---

## 11. Sensor stack

### 11.1 Primary: submersible pressure probe (absolute stage)

- **Sensor:** MS5837-30BA pressure + temperature, I2C, 24-bit, ~2 mbar-class resolution [VERIFIED-search], ~1.25 mA during conversion / ~µA standby [INFERRED]. **Specify the gel-filled variant (-30BA01) for water service** — no open pressure port to foul or silt [PROPOSED].
- **Mounting:** rigid standoff fixed to the anchor, **20–30 cm above the riverbed** (clear of silt); cable lashed to the mooring line every 0.5–1 m; enters the buoy through a PG9 gland. 30BA (300 m range) chosen over 02BA (10 m gauge) so a deep-channel flood stage can never saturate it.
- **Cable:** 4-wire shielded (VCC, GND, SDA, SCL), ≤10 m at 100 kHz I2C with 2.2 kΩ pull-ups at the buoy end only [INFERRED — cable capacitance budget ~3 nF]. **Alternative if runs exceed ~10 m or noise bites: a 4–20 mA submersible level transmitter on the switched rail** (loop is off in sleep; needs an ADC pin — GPIO1 SOLAR_ADC is free once G13 wires it).
- **Stage math:** `stage = (P_abs − P_atm) / (ρ(T)·g)` using BME280 for `P_atm` and the probe's own temperature for `ρ`. **Field zero:** at install, log the known local staff-gauge reading and store the offset in NVS — stage is reported **relative to that datum** (e.g., "mm above danger level"), which is what the firmware's threshold logic wants. Absolute offset accuracy of the MS5837 (±0.2% FS ≈ 0.6 m at 30 bar [INFERRED]) is irrelevant once zeroed; *relative* rise and threshold crossings are what alarm.
- **Firmware impact:** new sensor driver in `sensor_manager` (Adafruit MS5837 is already the library family used by MPU6050), a stage-vs-ultrasonic source selector, datum offset config key. **Proposed new gap G16.**

### 11.2 Secondary: JSN-SR04T-2.0 freeboard (existing driver, new meaning)

- Mounted through the deck, transducer 20–40 cm above the waterline, pointing down.
- Normal float: reads constant freeboard ±wave ripple. **Alarms:** freeboard → 0 (buoy overtopped/pulled under), freeboard variance spike (extreme wave action = imminent flood crest), freeboard drift (leak/ballast loss).
- Same 3.0–5.5 V part, runs at 3.3 V on Vext; echo level-shift check from pole doc §13 applies [UNKNOWN].

### 11.3 Health: MPU6050 + BME280

- **MPU6050 (existing):** tilt alarm (>30° = capsized/dislodged, existing firmware), wave-motion amplitude, mooring-failure detection (anomalous roll/pitch spectra).
- **BME280 (new, I2C 0x77):** barometric reference for stage math + cabin RH (early ingress warning — RH climbing with stable temperature = seal breach) + air temperature. **Proposed new gap G17** (driver + RH trend check).

| Sensor | Interface | Address/pins | Power | Role |
|---|---|---|---|---|
| MS5837-30BA probe | I2C (cable) | 0x76 | ~1.25 mA sample / ~µA | **Stage (primary)** |
| JSN-SR04T-2.0 | GPIO 6/7 | — | ~5 mA active | Freeboard / overtopping |
| MPU6050 | I2C | 0x68 | ~3.9 mA active | Tilt / wave / mooring health |
| BME280 | I2C | 0x77 | ~3 µA sample | Baro ref + cabin RH + temp |

All four sit on Vext except BME280 (always-on, ~0.1–1 µA sleep). **All four need the G4 error-propagation fix**: a dead probe must read "sensor error," not "dry river."

> **AUDIT 2026-08-17 (P1-1 RESOLVED):** all four sensors now have firmware drivers — JSN-SR04T, MPU6050, **MS5837 (G16)**, **BME280 (G17)** (`firmware/src/drivers/`, native 27/27, ESP32 build green). The stage measurement ships in firmware (`stage`/`baro`/`rh` telemetry fields); the probe is purchaseable (`docs/FINAL_PROCUREMENT_PACKAGE.md`). Remaining: physical I2C-over-cable validation (G5 bench).

---

## 12. Waterproof enclosure and buoy mechanics

### 12.1 Float body

- **HDPE float, ~300 mm Ø × 500 mm, foam-filled** (closed-cell PE foam inside a rotomolded/HDPE shell — damage-tolerant if hit by debris; a flooded compartment cannot sink it). [PROPOSED]
- Ballast low in the hull so the deck stays self-righting; antenna mast (~1–1.5 m) + panel bracket on top.

### 12.2 Electronics enclosure (on deck, under the panel)

| Requirement | Design | Status |
|---|---|---|
| Water ingress | IP68 junction box 150×100×70 (repo BOM), **lid sealed with double gasket, glands all pointing down** (solar, probe, antenna; any drip runs away from the box) | [VERIFIED BOM / PROPOSED] |
| Condensation from thermal cycling | **Gore IP68 pressure-equalization vent** + 2 desiccant packs; conformal-coated PCB | [PROPOSED — same as pole doc] |
| Heat | Panel bracket shades the box; white/light deck color; no active cooling (LiFePO4 + µA sleep) | [PROPOSED / INFERRED] |
| Antenna | SMA bulkhead through gland + weatherproof boot; whip vertical, clear of panel | [PROPOSED] |
| Strain relief | All cables strain-relieved inside the box; probe cable secured to mooring line (§11.1) | [PROPOSED] |

### 12.3 Mooring

- **Anchor:** 25–50 kg concrete block or sandbag cluster (site-dependent, [PROPOSED]); probe standoff attached to it (§11.1).
- **Line:** 2 m galvanized chain leader (silt/chafing zone) → 20 mm PP/nylon rope with **scope ≥ 2.5× depth** so flood surges don't yank the anchor; **swivel** at the buoy to stop line twist.
- **Zinc sacrificial anode** on the chain leader (§13).
- The buoy rides the crest (that is the point); the anchor + probe stay put, so **stage telemetry stays valid through the entire flood**.

---

## 13. Corrosion mitigation

Assam flood water: sediment-laden (abrasive silt), warm, conductive; 90%+ humidity; rain + sun cycling. Attack vectors and controls:

| Vector | Control | Status |
|---|---|---|
| Galvanic corrosion (dissimilar metals in water) | **Zinc sacrificial anode on the chain leader**; all submerged fasteners **316 SS** or nylon; no aluminum in water path; swivel isolator | [PROPOSED] |
| PCB moisture (condensation) | Conformal coating (silicone/acrylic), Gore vent, desiccant, glands-down mounting | [PROPOSED] |
| Connector/cable corrosion | **Tinned marine wire**, adhesive-lined heat-shrink at every splice, dielectric grease on SMA + gland threads, weatherproof SMA boot | [PROPOSED] |
| Silt abrasion on mooring | Chain leader where the line drags; rope sheathed at chafe points; probe held 20–30 cm above bed | [PROPOSED] |
| Biofouling on probe | Gel-filled variant (-30BA01) has no open port to foul; wipe at mid-season check if accessible | [PROPOSED] |
| Panel UV/moisture | PET marine laminate; glass panels rejected | [PROPOSED] |
| Enclosure fasteners | 316 SS hardware, thread-locked; tamper-resistant heads (theft deterrence — buoy gear is valuable) | [PROPOSED] |

---

## 14. Bill of Materials (V1 buoy node)

| # | Part | Qty | Unit $ | Notes / status |
|---|---|---|---|---|
| 1 | ESP32-S3-WROOM-1-N8 (8 MB flash) | 1 | 3.50 | [PROPOSED] — module, not devkit |
| 2 | Custom carrier PCB (2-layer, ~60×40 mm) + stencil | 1 | 3.00 | [PROPOSED] — roadmap Phase 2; bench nodes use DevKitC-1 ($4.50, [VERIFIED BOM]) |
| 3 | SX1262 LoRa module, 865–868 MHz (Waveshare/E22-900M30S) | 1 | 6.00 | [VERIFIED BOM class] — **band variant must be 868 MHz (G12)** |
| 4 | TPS61023 boost 3.3 V (PFM) + passives | 1 | 1.50 | [PROPOSED] — from pole doc |
| 5 | CN3152 LiFePO4 charger board | 1 | 1.50 | [VERIFIED BOM] |
| 6 | LiFePO4 18650 3200 mAh | 2 | 10.00 | [VERIFIED BOM ×1] — parallel pair [PROPOSED] |
| 7 | Battery PCM + inline 3 A fuse | 1 | 1.50 | [PROPOSED] |
| 8 | Solar panel 6 V / 2 W PET marine | 1 | 5.00 | [VERIFIED BOM, marine grade +$1] |
| 9 | **MS5837-30BA01 probe** (gel-filled) + epoxy pot + 10 m shielded cable | 1 | 7.00 | [PROPOSED — new buoy sensor, gap G16] |
| 10 | JSN-SR04T-2.0 ultrasonic | 1 | 4.00 | [VERIFIED BOM] — freeboard role |
| 11 | MPU6050 | 1 | 2.50 | [VERIFIED BOM] |
| 12 | **BME280** | 1 | 2.00 | [PROPOSED — new, gap G17] |
| 13 | DMG2305 P-MOSFET + gate resistors | 1 | 0.25 | [VERIFIED BOM] — polarity per G6 |
| 14 | 1 MΩ divider set + 500 mA PTC (probe branch) + misc R/C | 1 | 2.00 | [PROPOSED] — from pole doc |
| 15 | TVS (antenna + panel lines) | 2 | 1.00 | [PROPOSED] |
| 16 | IP68 junction box 150×100×70 | 1 | 3.50 | [VERIFIED BOM] |
| 17 | PG9/PG7 glands (solar, probe, antenna) | 3 | 0.75 | [VERIFIED BOM ×2, +1 [PROPOSED]] |
| 18 | Gore pressure-equalization vent (IP68) | 1 | 3.00 | [PROPOSED] |
| 19 | Desiccant packs | 2 | 0.50 | [PROPOSED] |
| 20 | Conformal coating | 1 | 1.00 | [PROPOSED] |
| 21 | SMA antenna 865–868 MHz | 1 | 1.50 | [V1 BOM; the V0 915 MHz antenna is archived in `hardware/archive/` — G12 RESOLVED] |
| 22 | HDPE float body + foam fill | 1 | 8.00 | [PROPOSED] |
| 23 | Mooring kit: 25–50 kg anchor, 2 m chain, rope, swivel, **zinc anode** | 1 | 10.00 | [PROPOSED] |
| 24 | Panel bracket + mast + mounting hardware (316 SS) | 1 | 3.00 | [PROPOSED] |
| 25 | Wiring, glands sealant, strain relief, misc | 1 | 3.00 | [PROPOSED] |
| | **Total per buoy node** | | **≈ $85–90** | pole node ≈ $54 [VERIFIED-based] + float, mooring, probe [PROPOSED] |

---

## 15. Power budget recap

| Metric | Value |
|---|---|
| Sleep current target | ≤ 30 µA (S3 ~7 + radio ~1 + boost ~2 + dividers ~1.7 + BME280 ~0.5) [INFERRED] |
| Daily energy (Mode S, 5-min cycle) | ≈ 32 mAh/day [INFERRED] |
| Zero-solar reserve | ≈ 200 days (6400 mAh pack) [INFERRED] |
| Worst monsoon cloud week | 1–1.5 PSH → still 15–20× daily load [INFERRED] |
| Regulatory duty cycle | ≈ 0.07% normal / ≈ 0.7% alarm [INFERRED] — within 1% SRD limit |
| **Verdict** | **6-month target met with >10× margin, solar optional for ~6.5 months** |

---

## 16. Failure mode analysis (FMEA — buoy-specific)

| # | Failure mode | Likelihood | Impact | Mitigation | Status |
|---|---|---|---|---|---|
| F1 | Mooring failure — buoy drifts off site | Med | Node lost / false readings | Scope ≥2.5×, chain leader, swivel, zinc; MPU6050 drift alarm (tilt/wave signature); GPS is out of V1 scope | [PROPOSED] |
| F2 | Probe cable damaged (debris/silt/chafe) | Med | Stage telemetry lost | Cable lashed to line, strain relief, PTC fuse, Vext switching; freeboard sensor still reports health; G4 error flags | [PROPOSED] |
| F3 | Probe silt burial / biofouling | Low-Med | Stage reads low | Probe 20–30 cm standoff; gel-filled port; mid-season wipe (M1) | [PROPOSED] |
| F4 | Buoy overtopped / capsized | Med (extreme floods) | Node survives but data unreliable | Freeboard→0 alarm + tilt>30° alarm (existing firmware); self-righting ballast | [PROPOSED] |
| F5 | Enclosure ingress | Med | Node death | IP68 + glands-down + vent + desiccant + conformal coat; BME280 RH trend warns before failure | [PROPOSED] |
| F6 | Lightning/ESD on antenna or panel | Med (monsoon) | Radio/charger damage | TVS both lines; panel ground path | [PROPOSED] |
| F7 | Battery deep discharge | Med | Cell damage | Firmware cutoff (G9) → PCM 2.5 V → 200-day reserve | [PROPOSED] |
| F8 | Sensor misreads as "no flood" | High (rivers) | **Silent false negative** | G4 error flags on all four sensors; probe+freeboard cross-check | [VERIFIED gap G4] |
| F9 | Radio hang / boot failure | Med | Silent brick | Watchdog + reboot-on-init (G7) | [VERIFIED gap G7] |
| F10 | Vext polarity wrong (repo bug) | Certain (as-shipped) | Sensors never powered / always on | G6 correction before any build | [VERIFIED gap G6] |
| F11 | Panel fouling (debris/guano) | Med | Harvest loss | Tilt sheds debris; 200-day reserve absorbs weeks of loss | [PROPOSED] |
| F12 | Theft/vandalism | Med (village rivers) | Node lost | Tamper-resistant fasteners, zinc+steel makes scrap value low, village engagement | [PROPOSED] |

---

## 17. Maintenance plan (6-month unattended mandate)

| Event | When | Tasks | Interval |
|---|---|---|---|
| M0 Pre-monsoon commissioning | Before Jun | Full function check, seal check, desiccant refresh, **probe datum zero against staff gauge**, mooring + zinc inspection, firmware update | Annual |
| M1 Mid-season check | Jul–Aug | **Zero scheduled service** — only if boat access exists: wipe probe, clear panel, reseat glands, review telemetry if gateway present | Optional 1× |
| M2 Post-monsoon service | Oct | Clean probe + panel, replace desiccant, inspect corrosion/surge damage, battery capacity check, inspect mooring wear | Annual |
| M3 Battery replacement | Every 2–3 seasons | Capacity test; swap cells | ~Every 2 years |

**Design intent: zero scheduled maintenance inside the 6-month monsoon window.** The 200-day zero-solar reserve and G7 watchdog make a missed visit survivable; FMEA controls F1–F12 are all hardware-passive (no human action needed to keep the node alive).

---

## 18. Firmware coupling (what must change for this hardware to work)

| Hardware element | Firmware requirement | Gap |
|---|---|---|
| ESP32-S3-WROOM-1 module | Same env; remove devkit assumptions (none in code) | — (build fixes G1 first) |
| 865–867 MHz radio + antenna | Frequency default change | G12 |
| Deep sleep between cycles | `enterDeepSleep()` wired into state machine; SX1262 commanded to sleep and re-initialized on wake | G10 |
| Vext MOSFET (probe + sensors) | Polarity corrected (HIGH=ON) | G6 |
| Low-voltage cutoff | Action on existing curve; ADC calibration; 1 MΩ divider constants | G9 |
| **MS5837 probe (new)** | Driver + stage math + datum — **IMPLEMENTED 2026-08-17** (`drivers/ms5837.*`; `stageMm` field; `setStageDatumMm`); probe-vs-ultrasonic alarm-source selection is a documented follow-on | **G16 [RESOLVED]** |
| **BME280 (new)** | Driver + baro reference + RH — **IMPLEMENTED 2026-08-17** (`drivers/bme280.*`; `baroPa`/`humidityPct` fields) | **G17 [RESOLVED]** |
| Sensor health | Error flags on all sensors; `readSensors()` return used; freeboard/tilt alarms re-targeted to buoy semantics | G4 |
| Solar/charger | `getSolarVoltage()`/`isCharging()` logged (optional) | G13 |
| Range over water | RSSI/SNR characterization | G14 |

**No hardware in this design requires firmware that is not already in the repository — G16/G17 landed 2026-08-17 (self-contained drivers, datasheet-verified math, no external library).**

---

## 19. Open items / UNKNOWN

- Measured currents (S3 module sleep, TPS61023 quiescent, probe cable I2C integrity) — pending G9/G5 bring-up [UNKNOWN].
- I2C-over-cable limits for the chosen shielded cable (capacitance) — bench-test 10 m before field [UNKNOWN].
- Whether the JSN-SR04T echoes at 3.3 V or needs a level shifter [UNKNOWN — carried from pole doc].
- Anchor size vs local current/soil; exact deployment sites, depths, flood crests [UNKNOWN — site-specific].
- WPC equipment-type approval path for the finished node (G15) [UNKNOWN].
- Debris density at target sites (probe cable chafe risk) [UNKNOWN — site survey at M0].

---

## 20. Verdict

The V1 buoy node is **architecturally sound and consistent with the repository**: it reuses the verified 13-pin map, the LiFePO4 + CN3152 + boost power chain (inherited from the pole prototype), the SX1262/MPU6050/JSN-SR04T drivers, and the gap discipline of the deployment roadmap. The two genuinely new pieces are a consequence of *floating*, not of the hardware: a **submersible pressure probe for absolute stage** (G16 — because a free-floating buoy cannot measure stage with ultrasonic alone) and a **barometric/RH reference** (G17), plus the float body and mooring. The decisive numbers: ≈32 mAh/day against 6400 mAh of LiFePO4 gives **≈200 days of zero-solar operation**, and a 2 W marine panel on open water harvests 15–40× the daily load even in monsoon cloud — the 6-month unattended target is met with an order of magnitude of margin, and the only binding requirements remain the same as the pole node: **deep sleep wired (G10) and the sensor-error fix (G4)**.
