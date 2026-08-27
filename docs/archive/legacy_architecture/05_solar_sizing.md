# 05 — Solar Sizing Calculations — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/05_solar_sizing.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] repo/build/datasheet/search · [INFERRED] derived · [PROPOSED] design choice

---

## 1. Design inputs

| Input | Value | Basis |
|---|---|---|
| Daily load (Mode S) | **32 mAh/day @ 3.3 V** | `04_power_architecture.md` §4 |
| Panel | 6 V / 2 W monocrystalline, PET marine | `02_bill_of_materials.md` #11 |
| Panel electrical | Vmp ≈ 5.5 V · Imp ≈ 0.36 A · Voc ≈ 6.5–7.2 V (cold) | [INFERRED — typical 6 V panel] |
| Charger | CN3152 linear (no MPPT) | [VERIFIED BOM] |
| Insolation, Assam | Annual avg < 4 kWh/m²/day [VERIFIED-search — IISc study]; monsoon 2.5–3 PSH; worst cloud weeks 1–1.5 PSH | [INFERRED — same as pole doc §6.1] |
| Site advantage | Buoy in open water = full sky, no canopy (better than every pole site) | [PROPOSED] |

---

## 2. Efficiency chain

| Stage | Efficiency | Basis |
|---|---|---|
| Panel → battery (linear charger) | η_chg ≈ Vbat/Vpanel ≈ 3.42/5.5 ≈ **0.62–0.66** | Linear chargers: η = V_bat / V_panel [INFERRED] |
| Battery → 3.3 V rail (boost) | η_boost ≈ **0.90** | TPS61023 datasheet class [INFERRED] |
| Panel → load (end-to-end) | η_total ≈ 0.64 × 0.90 ≈ **0.58** | — |
| Panel derating (dirt, aging, temp) | 0.75 | [INFERRED — 20 % dirt + 5 % aging + margin] |

**Verdict on charger choice:** a linear charger wastes ~35 % of panel power as heat (the price of simplicity + the repo's CN3152). An MPPT charger (CN3791, +$1) recovers ≈ 1.4× harvest — *not needed* given the huge margin below, but the first upgrade lever if sites prove darker than modeled (§6).

---

## 3. Harvest calculation

Usable energy to the 3.3 V rail per day:

```
E_usable (Wh)  = P_panel × PSH × η_total × derating
               = 2 W × PSH × 0.58 × 0.75
               = 0.87 Wh/PSH
Q_usable (mAh @3.3 V) = E_usable / 3.3 V = 264 mAh per PSH
```

| Condition | PSH | Usable/day | vs 32 mAh load |
|---|---|---|---|
| Clear dry-season day | 4.5 | ~1190 mAh | **37×** |
| Monsoon average | 3.0 | ~790 mAh | **25×** |
| Monsoon cloudy | 1.5 | ~400 mAh | **12×** |
| Worst cloud week | 1.0 | ~265 mAh | **8×** |

Even at the worst credible week, harvest is **8× the daily load** — the buoy is energy-positive year-round with the 2 W panel. (Without derating, pole doc §6.2's 15–50× figures apply.)

---

## 4. Charging balance

| Question | Answer | Basis |
|---|---|---|
| Does the daily load need the panel? | No — pack alone ≈ 5–6 months (§06) | Solar buys margin + cell health |
| Charge current available | Imp ≈ 360 mA; CN3152 PROG set to ~400 mA → panel-limited at ≈ 330 mA | [INFERRED] |
| Time to refill 1 day's load | 32 mAh / 330 mA ≈ **6 min** of full sun | — |
| Time to refill pack from 50 % DOD | 3200 mAh / 330 mA ≈ 10 h full sun | Battery rarely deep — pack floats at ~full through monsoon |
| Battery full → charger float | 3.65 V termination; pack sits at float, minimal trickle | [INFERRED — CN3152-class] |

**Key insight:** because the pack floats at ~full, the charger almost always runs in CV/float — the panel is massively over-provisioned by design so that even weeks of 1 PSH cloud cannot drive the pack below float.

---

## 5. Panel mounting & environmental derating

| Factor | Control | Effect |
|---|---|---|
| Tilt | 15–20° facing south (self-cleaning in rain) | Reduces dirt/guano accumulation; near-optimal for Assam latitude 26°N in monsoon [INFERRED] |
| Shading | Panel bracket clears deck; no mast shadow on panel | — |
| Heat | PET laminate + airflow gap under panel | Panel efficiency −0.4 %/°C above 25 °C; ~5 % loss at 40 °C — included in derating |
| Debris | Tilt sheds leaves; check M1 | — |
| UV | PET marine laminate (glass rejected) | — |

---

## 6. Sensitivity & alternatives

| Option | Harvest gain | Cost | Verdict |
|---|---|---|---|
| **Keep 6 V / 2 W + CN3152** | — | $5 + $1.50 | **V1 baseline** — 8–37× margin |
| 3 W panel (same charger) | +50 % | +$2 | Only for shaded/obstructed sites |
| CN3791 MPPT charger | +40 % (recovers linear loss) | +$1 | First upgrade if field data shows darker sites (G14 soak) |
| 9 V / 3 W + MPPT | +100 % | +$4 | Overkill for open water |

**Recommended: freeze the 6 V / 2 W + CN3152 baseline; hold the MPPT/3 W option open pending the 14-day monsoon soak (G14) measurement.**

---

## 7. Conclusion

With the 2 W marine panel on an open-water buoy, **harvest exceeds load by 8–37× across the entire modeled insolation range, including the worst monsoon cloud week**, and the pack would float at full charge through the season. Solar is not the constraint; **deep-sleep firmware (G10) is** — the panel only needs to offset 32 mAh/day, which 6 minutes of sun does.
