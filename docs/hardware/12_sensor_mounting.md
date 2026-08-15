# 12 — Sensor Mounting Design — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/12_sensor_mounting.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] repo/build · [INFERRED] derived · [PROPOSED] design choice · [UNKNOWN] no evidence

---

## 1. Sensor placement summary

| Sensor | Location | Mounting | Purpose |
|---|---|---|---|
| **MS5837-30BA01 probe** | Riverbed, at anchor | 20–30 cm standoff off anchor weight | **Absolute stage** (primary) |
| JSN-SR04T | Deck, downward | Bracket through deck, transducer 20–40 cm above waterline | Freeboard / overtopping / waves |
| MPU6050 | Carrier PCB | Soldered, inside deck box | Tilt / wave / mooring health |
| BME280 | Carrier PCB | Soldered, inside deck box | Baro ref + cabin RH + temp |

---

## 2. Probe (submerged) — the mission sensor

### 2.1 Geometry

```
   buoy deck
     │  I2C cable (4-wire shielded) lashed to mooring line every 0.5–1 m
     │
   mooring line (PP rope + 2 m chain leader near bed)
     │
   anchor ──┬── probe standoff: 316 SS or HDPE tube, rigid
            │     └── probe pot (epoxy) 20–30 cm ABOVE the bed
            └── zinc anode (chain leader)
```

- **Why 20–30 cm above the bed:** clear of silt clouds (sediment adds pressure noise + abrasion) while staying in the near-bottom water column where stage is unambiguous.
- **Why lashed to the line:** the cable takes zero load; the anchor holds the probe datum fixed even as the buoy rises 5 m in flood.
- **Cable spec:** 4-wire shielded (VCC, GND, SDA, SCL), ≤ 10 m, 100 kHz I2C, 2.2 kΩ pull-ups at buoy end only [INFERRED — capacitance budget ~3 nF]. **Bench-test 10 m integrity before field (UNKNOWN → resolve at G5).**

### 2.2 Calibration (stage datum)

```
stage_mm = (P_abs − P_atm) / (ρ(T) × g) − datum_offset_mm
```

1. At install (M0), read the local **staff gauge** or a handheld depth measurement.
2. Compute the probe's reading at that known stage → store `datum_offset` in NVS (G16).
3. Firmware reports **stage relative to datum** (e.g., "mm above danger level") — matches the existing `water` field semantics and the 200 mm alarm threshold.
4. Absolute sensor offset (±0.2 % FS ≈ 0.6 m at 30 bar [INFERRED]) is **irrelevant after zeroing** — what matters is relative rise and threshold crossing.

### 2.3 Health monitoring

- Probe + BME280 pressure cross-check: `P_abs − P_atm` should track water depth; if it jumps or freezes → probe fault (G4 error flag).
- Freeboard (JSN-SR04T) provides an independent *rate-of-rise* signal: the buoy riding the crest + probe stage should agree in direction.

---

## 3. JSN-SR04T (deck, freeboard)

| Parameter | Value | Basis |
|---|---|---|
| Mounting | Through-deck bracket, transducer faces straight down | — |
| Look-down distance | 20–40 cm above calm waterline | ±wave margin; keeps beam on water, not deck |
| Beam | ~60° cone; must not intersect deck/mast | Position at hull centerline, clear of panel bracket |
| Range expected | 20–40 cm (constant freeboard) | Alarm at < 5 cm (overtopping) and variance spike (waves) |
| Power | Vext rail, ~5 mA while ranging | off in sleep |
| Echo level | 3.3 V vs 5 V variant [UNKNOWN] | verify at G5; add divider if 5 V |
| Fouling | Debris/vegetation on transducer face | tilted mount sheds; check M1 |

**Mounting rule:** transducer below any deck protrusion; a clear downward cone to the water; bracket 316 SS with rubber isolation (no metal-on-plastic resonance).

---

## 4. MPU6050 & BME280 (on PCB)

- **MPU6050** on carrier PCB: orientation marked on silkscreen (axes relative to buoy: X = bow, Y = port, Z = up). Tilt zeroed at M0 (calm water); firmware alarm > 30° from vertical (existing logic).
- **BME280** on carrier PCB, **inside the deck box** (it measures *cabin* RH for ingress detection, and atmospheric pressure — both are box-ambient quantities). Expose the pressure port to box air only (it is sealed in the box; vent equalizes box↔outside pressure, so box pressure ≈ ambient [INFERRED]).
- Both on I2C: addresses 0x68 / 0x77 (§03). BME280 SDO strapped to 3V3 on the PCB (address 0x77) — no jumper.

---

## 5. Cable routing & connectors

| Cable | Route | Protection |
|---|---|---|
| Probe (10 m) | Box gland → deck → down bridle → lashed to mooring | Strain relief at box, ties every 0.5–1 m, sacrificial sleeve at anchor end |
| Solar | Panel junction → box gland | Tinned wire, adhesive heat-shrink at splice, drip loop before gland |
| Antenna | SMA bulkhead (box wall) → mast | Weather boot, dielectric grease |
| USB (bench) | Box port, capped in field | Plugged + sealed when deployed |

**All glands exit downward; all internal connections strain-relieved; all splices tinned + heat-shrunk + greased** (§09/§10).

---

## 6. Alignment & trim checks (M0)

1. Waterline at 1/3 hull height, list < 3° (ballast — §11).
2. JSN-SR04T freeboard in the 20–40 cm window on calm water.
3. Probe datum zeroed against staff gauge; stage agrees within ±3 cm [INFERRED — achievable with the 24-bit sensor + field zero].
4. MPU6050 tilt zeroed; BME280 RH logged.
5. I2C scan shows all three addresses; probe cable integrity confirmed at full deployed length.

---

## 7. Verdict

The sensor mounting splits cleanly by environment: **the probe owns absolute stage and lives in the water; everything else is on the buoy and reports health.** The only unknowns are the I2C-over-10 m cable and the ultrasonic echo level — both resolved by cheap bench tests (G5) before the M0 field gate. Calibration is a one-time datum zero, not ongoing maintenance.
