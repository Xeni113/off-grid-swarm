# 08 — Protection Circuitry — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/08_protection_circuitry.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] datasheet · [INFERRED] derived · [PROPOSED] design choice

Protection philosophy for a 6-month unattended node: **every exposed line gets a clamp; every power path gets a fuse; every failure must fail *safe* (to sleep or to service, never to fire or to silent death).**

---

## 1. Fault matrix

| # | Line / node | Threat | Device | Spec / placement | Fails to |
|---|---|---|---|---|---|
| P1 | Panel input | Lightning surge, cold Voc overvoltage, reverse current at night | 6.8 V TVS (SMBJ6.0A-class) + SS34 Schottky | At charger input, before CN3152 | No charging (safe) |
| P2 | Battery pack | Over-discharge, overcurrent, short | PCM (2.5 V UVP, OCP, short) | On pack, before fuse | Latch-off → service (cell preserved) |
| P3 | Battery → boost | Hard short on 3.3 V rail / wiring | Inline 3 A fuse (PTC preferred) | Between PCM and boost input | Open (safe) |
| P4 | Boost output | Overcurrent, inductor saturation | TPS61023 internal current limit + thermal; 4.7 µH I_sat ≥ 1 A | IC + passives | Foldback |
| P5 | Vext rail | Sensor fault, probe cable short | DMG2305 (max 1 A-class) + 500 mA PTC on probe branch | After Vext switch | Branch open; rest of rail alive |
| P6 | Probe cable (10 m) | Debris chafe → short or open; ESD | 500 mA PTC + TVS at connector + 100 Ω series on SDA/SCL | Connector end | Cable fault isolated |
| P7 | Antenna | Lightning/ESD on RF | TVS/ESD diode at SMA (USBLC6-2SC6-class) | At SMA bulkhead | Radio dead (safe) |
| P8 | USB-C (commissioning) | ESD, overcurrent | ESD array + 500 mA PTC on VBUS | At port | Port dead, node alive |
| P9 | ADC inputs (GPIO1/2) | Overvoltage from divider fault | 1 MΩ divider (inherent), 3.3 V clamp diodes | At ADC pins | Clamp |
| P10 | ESP32 supply | Brownout, inrush | Brownout detector (enabled) + 10 µF bulk + 100 nF/IC | — | Reset (safe, watchdog G7) |
| P11 | I2C bus (short cable, sensors) | Sensor fault pulling bus | 100 Ω series + pull-ups only at buoy end | Bus | Dead sensor detectable (G4) |
| P12 | Radio supply | PFM burst noise | LC filter (1 µH + 10 µF) on radio rail only | Radio VCC | — (performance, not safety) |

---

## 2. Key protection details

### 2.1 Panel line (P1) — the monsoon-critical one
- The 6 V panel's **cold-morning Voc can reach ~7.2 V** — above the CN3152's nominal 4.4–6 V input and near its abs-max [INFERRED]. The **6.8 V TVS clamps** any excursion; the **SS34 Schottky** (in series, forward) blocks night-time reverse drain through the charger.
- TVS placement: directly at the charger input, shortest possible trace to panel connector.

### 2.2 Battery (P2/P3) — layered cutoff
1. Firmware acts first on the existing 2.80 V curve (G9) — enters deep sleep with minimal wake.
2. If firmware fails (hang), **PCM UVP at 2.5 V** latches off — cell never goes below 2.5 V.
3. **3 A fuse/PTC** protects the boost input and rail against hard shorts.
Order matters: firmware cutoff (recoverable remotely) → PCM (needs service, preserves cell) → fuse (rare).

### 2.3 Probe cable (P6) — buoy-specific
The 10 m probe cable is the node's most-exposed conductor (dragging in debris zone). Protection is layered:
- **500 mA PTC** on probe VCC (after Vext switch) — a nicked cable opens itself, rest of node keeps working.
- **TVS + 100 Ω series** on SDA/SCL at the connector — ESD from silt/static, and current-limiting if the cable is crushed.
- The probe is on the **Vext switched rail** — powered only ~4 s/cycle, so even a dead short is an intermittent, fuse-protected event.

### 2.4 Antenna (P7)
SMA is a lightning entry point on a floating conductive mast in a thunderstorm region. TVS to ground at the bulkhead; the mast should have a **lightning rod / down-conductor** option if sites are exposed (see `10_corrosion_mitigation.md` §5).

### 2.5 Reverse polarity & assembly faults
- Panel: Schottky handles reverse hookup.
- Battery: PCM + fuse block reverse polarity (verify at M0).
- All connectors keyed (2-pin Molex-class) to prevent assembly errors.

---

## 3. Design-for-safety rules

1. **No single-point-of-failure without a backup**: battery cutoff has three layers (P2/P3 + firmware); probe fault is isolated from the node (P6); radio death doesn't kill sensing (independent rails).
2. **All protection devices fail open or latch**: never fail-short to battery without a fuse upstream.
3. **Every PCB external port has TVS**: panel, antenna, probe, USB — four ports, four clamps (P1, P6, P7, P8).
4. **Bring-up verification (G5)**: prove each clamp with a lab surge/overvoltage test before field deployment:
   - Panel: apply 8 V → TVS clamps, charger survives.
   - Probe: short SDA to GND → PTC opens, node keeps running.
   - Battery: discharge to 2.5 V → PCM latches, cell recovers to 3.2 V after service.

---

## 4. Bill-of-materials impact

| Device | Qty | Cost | In BOM |
|---|---|---|---|
| 6.8 V TVS + SS34 Schottky | 2 | $0.50 | #14 (panel clamp) |
| TVS pair (antenna + panel) | 2 | $1.00 | #5 |
| Battery PCM + 3 A fuse | 2 | $1.50 | #7, #8 |
| 500 mA PTC (probe) | 1 | — | #13 (misc R/C) |
| USB ESD + PTC | 1 | — | #28 (misc) |
| **Total protection content** | | **≈ $3.00** | **≈ 3.5 % of node cost** |

Protection is ~3.5 % of the node cost and is the difference between a 6-month unattended deployment and a 2-week visit schedule. **No protection line is optional in V1.**
