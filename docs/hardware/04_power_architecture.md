# 04 — Power Architecture — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/04_power_architecture.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] repo/build · [INFERRED] derived · [PROPOSED] design choice · [UNKNOWN] no evidence

---

## 1. Topology

```
  2× LiFePO4 18650 (∥)
  2.8–3.4 V ──► PCM ──► 3 A fuse ──► TPS61023 boost ──► 3V3_ALWAYS (3.3 V ±3 %)
                                        │ PFM, Iq ≈ 2 µA [INFERRED]
                                        ├── ESP32-S3-WROOM-1 (always-on)
                                        ├── SX1262 (always-on, commanded to sleep — G10)
                                        ├── BME280 (always-on, ~0.1–1 µA sleep)
                                        └── GPIO15 ─► DMG2305 ─► Vext (off in sleep)
                                              └── JSN-SR04T · MPU6050 · MS5837 probe
```

**Why boost (not LDO, not direct-cell):** the 3.2 V cell cannot regulate through a 3.3 V LDO (documented path is non-functional — pole doc §2); direct-cell runs the ESP32-S3 outside its 3.0–3.6 V operating window at the top of charge and browns out early on discharge. A PFM boost is the only topology that keeps sleep current in the tens-of-µA range.

---

## 2. Load states

| State | Duration | Current | What is on |
|---|---|---|---|
| Deep sleep | ~295 s of every 300 s | ≤ 30 µA | S3 RTC (7 µA), SX1262 sleep (1 µA), boost (2 µA), 1 MΩ dividers (1.7 µA), BME280 sleep (~0.5 µA) [all INFERRED] |
| Awake, sensors | ~4 s | ~35–55 mA | S3 active, sensors on Vext, BME280 sample |
| Awake, TX | ~100 ms | ~120 mA | SX1262 +22 dBm burst |
| RX window | 100 ms / 10 s in alarm, ~1 % normal | ~11 mA | SX1262 RX + S3 |

Per-cycle duty (normal): sleep 98.3 % · awake 1.7 % · TX 0.03 %.

---

## 3. Sleep budget (target ≤ 30 µA)

| Consumer | µA | Basis |
|---|---|---|
| ESP32-S3 RTC deep sleep | 7 | [VERIFIED-search] — real boards 10–30 [INFERRED] |
| SX1262 sleep | 1 | [VERIFIED datasheet 0.6–2 µA] |
| TPS61023 PFM Iq | 2 | [INFERRED] |
| ADC dividers 1 MΩ @3.3 V | 1.7 | [INFERRED — Ohm] |
| BME280 sleep | 0.5 | [INFERRED] |
| PCB leakage / misc | ~3 | [INFERRED] |
| **Total** | **≈ 15–30 µA** | Measure at G9; roadmap <20 µA reachable with 1 MΩ + PFM + module (not devkit) |

---

## 4. Daily energy (Mode S — the only mode that meets 6 months)

| Consumer | Daily energy |
|---|---|
| Sleep 288 × (295 s × 25 µA) | ≈ 0.6 mAh |
| Awake 288 × (5 s × 70 mA avg) | ≈ 28 mAh |
| RX windows | ≈ 3 mAh |
| **Total** | **≈ 32 mAh/day** |

Sensitivity: every µA of idle current scales battery/solar linearly. The largest lever is the SX1262 — **sleep (~1 µA) vs RX (5.5 mA) is a 5000× difference**; G10 (command radio to sleep) is the binding requirement, exactly as in the pole prototype.

For comparison — repository behavior *as-is* (radio always RX, rail never off, no sleep) burns ≈ 950 mAh/day ≈ **3.4 days per cell** [INFERRED from pole doc §5.2]. Deep sleep is not an optimization; it is the requirement.

---

## 5. Regulator details

| Parameter | TPS61023 (chosen) | Notes |
|---|---|---|
| Input range | 0.5–5.5 V (set UVLO ~2.5 V) | Covers 2.8–3.4 V cell window |
| Output | 3.3 V (±3 %) via FB divider | 1 % resistors |
| Iq (PFM light load) | ≈ 2 µA | [INFERRED] — why not MT3608 |
| Efficiency | ≈ 90 % at 1–10 mA, ≈ 85 % at 70 mA | [INFERRED — datasheet class] |
| Inductor | 4.7 µH, I_sat ≥ 1 A | TX burst 120 mA + margin |
| Caps | 22 µF in, 10 µF out + 100 nF per IC | — |

Radio rail gets an extra LC (1 µH + 10 µF) to isolate PFM burst noise [PROPOSED] — verify RX sensitivity at bring-up.

---

## 6. Rail switching & sequencing

- **Vext** (GPIO15 → DMG2305): HIGH = ON (G6 — firmware polarity wins; hardware doc corrected). Off in sleep; on for ~4 s per cycle (sensors + probe sample).
- **Probe branch:** 500 mA PTC after the Vext switch — isolates cable faults (nicked/crushed probe cable must not kill the node).
- **Boot sequencing:** boost powers 3.3 V immediately on battery connect; ESP32 EN RC (10 kΩ + 1 µF) delays release ~10 ms; no external sequencing needed (no high-current inrush loads).
- **Brownout:** ESP32 brownout detector kept enabled (default); with a regulated 3.3 V rail this is a last-resort trip, not a normal event.

---

## 7. Power telemetry (firmware)

| Signal | Source | Gap |
|---|---|---|
| Battery % / V | Existing curve + ADC (GPIO2, 1 MΩ divider) | G9 (calibrate constants + cutoff action) |
| Solar V / charging | Existing `getSolarVoltage()`/`isCharging()` (GPIO1) | G13 (wire + log; optional for operation) |
| Stage datum offset | NVS key | G16 |
| Sleep/awake duty | Not in repo — add counters | G10/G18 (optional) |

---

## 8. Budget verdict

| Scenario | Outcome |
|---|---|
| Nominal monsoon (3 PSH) | Solar harvest ≈ 30× load; pack floats at ~full |
| Worst cloud week (1 PSH) | Harvest ≈ 8× load; net positive |
| Zero sun, 30 days | 960 mAh = 15 % of pack; safe |
| Zero sun, 6 months | ≈ 5800 mAh used ≈ 90 % DOD — survives, but **solar is required in practice** to keep cells above cutoff and finish with margin |

**The 6-month target is met with >10× energy margin — binding requirements are G10 (sleep) and G9 (cutoff/calibration).**
