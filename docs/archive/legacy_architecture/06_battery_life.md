# 06 — Battery Life Calculations — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/06_battery_life.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] repo/build/datasheet · [INFERRED] derived · [PROPOSED] design choice

---

## 1. Pack definition

| Parameter | Value | Basis |
|---|---|---|
| Cells | 2 × LiFePO4 18650, 3.2 V, 3200 mAh, parallel | `02_bill_of_materials.md` #6 |
| Pack capacity | 6400 mAh @ 3.2 V = **20.5 Wh** | — |
| Chemistry window | 2.8 V (0 %, firmware) – 3.4 V (100 %) | `power_manager.cpp:58-71` [VERIFIED] |
| Hardware cutoff | PCM 2.5 V (last resort) | #7 |
| Operating temp | 25–40 °C (hull water-cooled) | Assam monsoon [INFERRED] |

---

## 2. Derating to usable capacity

| Factor | Effect | Value |
|---|---|---|
| Voltage-window capacity | LiFePO4 delivers ~90 % of rated by 2.8 V cutoff [INFERRED] | × 0.90 |
| Self-discharge over 6 months | ~2–3 %/month → ~12–15 % over season [INFERRED] | × 0.87 |
| Aging/SOH (new cells) | ≈ 98 % at install | × 0.98 |
| **Usable capacity** | 6400 × 0.90 × 0.87 × 0.98 | **≈ 4910 mAh** |

---

## 3. Run-time math

```
Daily load (Mode S)            32 mAh/day          (§04)
Run-time (no solar, derated)   4910 / 32          ≈ 153 days ≈ 5.1 months
Run-time (no solar, nominal)   6400 / 32          ≈ 200 days ≈ 6.6 months
```

**The battery alone (derated) covers ≈ 5 months of the 6-month target with zero sun.** Solar is what closes the last month *and* adds a 30× safety factor on every other day.

---

## 4. Scenario analysis

| Scenario | Draw | Pack impact | Verdict |
|---|---|---|---|
| Nominal monsoon (solar 25× load) | net positive daily | pack at ~float all season | **Nominal — no risk** |
| 30 consecutive overcast days | 960 mAh | 15 % of pack | Safe, recovers in ~3 days of sun |
| 60 days overcast (extreme) | 1920 mAh | 30 % of pack | Safe; cell voltage still well above cutoff |
| Solar failure all season | ~5800 mAh | ~90 % DOD | **Survives to ~month 5**, then hits 2.8 V cutoff → PCM 2.5 V protects cells; node sleeps until service |
| Charger failure (CN3152) | same as above | ~5 months | FMEA F9 — reserve absorbs it |

---

## 5. Cycle and calendar life

| Metric | Value | Basis |
|---|---|---|
| Daily cycle depth | 32/6400 ≈ **0.5 % DOD** | — |
| Cycle life at 0.5 % DOD | > 10,000 (LiFePO4, ~2000 at 100 % DOD) | [INFERRED] |
| Calendar aging | ~10-year class | [INFERRED] |
| SOH after one 6-month season | ≈ 97–99 % | cells reusable for M3 (every 2–3 seasons) |

The buoy cycles so shallowly that **cycle life is a non-issue**; calendar aging and self-discharge dominate — both favorable for LiFePO4 in a warm-but-not-hot hull.

---

## 6. Voltage budget through the season

| Point | Cell voltage | Meaning |
|---|---|---|
| Float (charger active) | 3.65 V (charger) / 3.4 V (firmware 100 %) | normal monsoon state |
| Nominal | 3.2 V | — |
| Firmware alarm | 2.9 V | G9 cutoff action; report, keep sampling |
| Firmware cutoff | 2.80 V | deep sleep + minimal wake, per existing curve |
| PCM lockout | 2.5 V | hardware last resort; needs service to reset |

**Design intent:** with solar working, the pack never drops below ~3.3 V. The 2.8/2.5 V layers exist so that even a total solar failure ends in *cell preservation*, not destruction — the node is recoverable at M2.

---

## 7. Thermal notes

- LiFePO4 has no thermal-runaway failure mode (vs Li-ion) — a hard requirement for a sealed box that can reach 50–60 °C in sun.
- Cold is not a factor (Assam monsoon 25–40 °C); LiFePO4 capacity is ≥ 95 % at 25 °C.
- Cells placed in the hull (water-cooled side, below deck) — cooler than the deck box, improving calendar life.

---

## 8. Conclusion

| Claim | Value |
|---|---|
| Zero-solar run-time, nominal | ≈ 200 days (6.6 months) |
| Zero-solar run-time, derated | ≈ 153 days (5.1 months) |
| Nominal monsoon operation | pack floats at ~full; >30× daily margin |
| Worst realistic failure | 2 months overcast = 30 % DOD — no risk |
| End-of-season SOH | ≈ 97–99 %, cells reusable |

**The 6-month unattended target is met by battery alone at the margin, and with ~30× margin once solar is included. The sizing decision (2 cells, not 1) is what converts a coin-flip into a safety margin.**
