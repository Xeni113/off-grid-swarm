# POWER_BUDGET_REVIEW — Phase F

**Date:** 2026-08-17 · **Author:** Independent Technical Auditor
**Scope:** audit every value behind the V1 endurance claim — battery math, sleep current, solar harvest, duty cycle, radio usage — and classify each as `[MEASURED]` / `[SIMULATED]` / `[ESTIMATED]` / `[UNKNOWN]`.
**Headline finding:** **every electrical consumption value in the budget is ESTIMATED or SIMULATED; none is MEASURED.** The derivation chain is internally consistent and firmware-verified at the *config* level, but the physical basis (µA sleep, mA TX/RX, mAh/day, Wh harvest) has zero HIL evidence. This is P1-3, not a documentation error.

---

## 1. Classification table

| Value | Number | Class | Evidence / basis |
|---|---|---|---|
| Pack capacity | 6400 mAh / 20.5 Wh (2× 3200 mAh @ 3.2 V) | **[VERIFIED]** (spec) | `BOM_FINAL.md` row 6; `06_battery_life.md` §1; sim `NODE_BATTERY_MAH=6400` |
| Chemistry window | 2.8 V (0 %) – 3.4 V (100 %) | **[VERIFIED]** (code) | `power_manager.cpp:58-71` (LiFePO4 curve interpolation) |
| Hardware cutoff | PCM 2.5 V | **[VERIFIED]** (spec) | `BOM_FINAL.md` row 7; `06_battery_life.md` §6 |
| **Deep-sleep current (whole node)** | **≤ 30 µA (target)** | **[ESTIMATED / UNMEASURED]** | sum of components below; **no µCurrent measurement exists** |
| — ESP32-S3 RTC deep sleep | 7 µA | **[ESTIMATED]** | Espressif datasheet class [VERIFIED-search]; real boards 10–30 µA [INFERRED] |
| — SX1262 sleep | 1 µA (0.6–2) | **[ESTIMATED]** | SX1262 datasheet [VERIFIED]; radio is now commanded to sleep (G10 fix) but **current never measured** |
| — TPS61023 boost idle | 2 µA | **[ESTIMATED / INFERRED]** | `04_power_architecture.md`; PFM-class; no bench value |
| — ADC dividers (1 MΩ) | 1.7 µA | **[ESTIMATED / INFERRED]** | derived from R value; 100 kΩ set would be ~17 µA (why 1 MΩ-class preferred) |
| — BME280 sleep | 0.5 µA (0.1–1) | **[ESTIMATED / INFERRED]** | `04_power_architecture.md`; driver now implemented (G17, 2026-08-17) but **current never measured** |
| **Awake, sensors** | ~35–55 mA for ~4 s | **[ESTIMATED / INFERRED]** | `04_power_architecture.md`; typical S3 active class |
| **TX burst** | ~120 mA for ~100 ms | **[ESTIMATED]** | SX1262 +22 dBm class; sim `TX_COST_MAH=0.0067` (120 mA × 0.2 s) |
| **RX window** | ~11 mA for 100 ms/10 s in alarm, ~1 % normal | **[ESTIMATED]** | `04_power_architecture.md`; SX1262 RX class |
| **Daily load (Mode S)** | **32 mAh/day** | **[ESTIMATED]** | `04_power_architecture.md` §04; derived from the unmeasured rows above |
| **Zero-solar endurance** | ≈ 153 days derated / ≈ 200 days nominal | **[ESTIMATED]** | `06_battery_life.md` §3: 4910/32 and 6400/32; correct arithmetic, unmeasured inputs |
| Usable-capacity derating | ×0.90 ×0.87 ×0.98 = 4910 mAh | **[ESTIMATED / INFERRED]** | `06_battery_life.md` §2 (voltage window, self-discharge, SOH) |
| **Solar harvest** | 15–40× daily load; monsoon 25× | **[ESTIMATED]** | `V1_HARDWARE_ARCHITECTURE.md`; `06_battery_life.md` §4 — **G14 soak pending, nothing measured** |
| Duty cycle (normal) | 5-min cycle, ~295 s sleep of 300 s | **[VERIFIED]** (config) | `config_manager.cpp:15` `txIntervalMs = 300000`; `telemetry_manager.cpp` sleep path |
| Duty cycle (alarm) | 30 s | **[VERIFIED]** (config) | `config_manager.cpp:16` `alarmIntervalMs = 30000` |
| Duty cycle (CONSERVE / CRITICAL) | 15 min / 1 h | **[VERIFIED]** (code) | `telemetry_manager.cpp:84-88`; `battery_recovery_manager.h` (1 h hibernation) |
| Sim sleep cost | 0.00025 mAh/min = 15 µA | **[SIMULATED]** | `simulation/mesh_simulator.py:35` — **1.7× optimistic vs the 30 µA target** (P2-3 in `AUDIT_FINAL.md`) |
| Sim TX / RX cost | 0.0067 / 0.0028 mAh | **[SIMULATED]** | `mesh_simulator.py:33-34` — derived from the ESTIMATED mA above |
| Sim battery model | linear mAh drain, no solar term, no energy states | **[SIMULATED]** | `mesh_simulator.py`; documented limitation (`TEST_COVERAGE_AUDIT.md` §5) |
| ADC FSR math | battery 6.2 V (1:1), solar 9.3 V (2:1), 11 dB atten | **[VERIFIED]** (code+doc) | `PIN_MAPPING.md`; firmware FSR; **attenuation behavior on silicon UNKNOWN** (P2 finding, `AUDIT_FINAL.md`) |

---

## 2. What the chain actually proves

- **Config level `[VERIFIED]`:** the firmware cadence (5 min / 30 s / 15 min / 1 h) is real code; the radio is commanded to sleep; VEXT is switched; the chemistry window and divider ratios are locked.
- **Arithmetic level `[VERIFIED]`:** 6400 mAh × derating ÷ 32 mAh/day = 153/200 days — the division is correct.
- **Physics level `[UNVERIFIED]`:** the numerator (mAh/day) rests entirely on estimated currents. If the measured sleep current is 80 µA instead of 30 µA (a realistic DevKitC-1 + boost + divider total), the daily load roughly doubles and zero-solar endurance halves to ≈ 75–100 days — still workable with solar, but the "≈ 5–6 months zero-solar" claim fails. **The single highest-value measurement in the project is the sleep current** (`V1_BENCH_PROTOTYPE_PLAN.md` step 9).

---

## 3. Items with no evidence at all

| Item | Class | Why it matters |
|---|---|---|
| Measured deep-sleep current of the assembled bench node | **[UNKNOWN]** | drives every endurance claim |
| Measured TX/RX current of the E22-900M30S at 865–867 MHz, +22 dBm | **[UNKNOWN]** | PA at band edge; sim TX cost is datasheet-class |
| Measured solar harvest (W-h/day) on the 6 V/2 W PET panel | **[UNKNOWN]** | 15–40× margin claim is an estimate; G14 soak is the gate |
| Brownout/recovery behavior at 2.8 V threshold | **[UNKNOWN]** | no node has ever been built |
| ADC attenuation behavior on silicon (11 dB) | **[UNKNOWN]** | affects battery % accuracy and `isCharging()` |
| Charger termination (CN3152 3.65 V) on the actual cells | **[UNKNOWN]** | module quality varies |

---

## 4. Decision-relevant conclusion

The power budget is a **coherent estimate with correct arithmetic**, suitable as a *design target* — not as a *procurement-freeze* basis. Every value marked `[ESTIMATED]`/`[UNKNOWN]` above must be replaced by a measurement from `docs/V1_BENCH_PROTOTYPE_PLAN.md` before the endurance claim is re-asserted. Until then:

1. The **≤ 30 µA / 32 mAh/day / 153–200 day** figures remain **[ESTIMATED]** and must be labeled as such in any downstream document.
2. The simulation sleep constant (15 µA) should be updated to the measured value when it exists (`AUDIT_FINAL.md` P2-3) — it is 1.7× optimistic today.
3. Purchase decisions do **not** depend on the budget's precision (cells/panel are the frozen parts either way), but **sizing confidence** and the 6-month mandate do.
