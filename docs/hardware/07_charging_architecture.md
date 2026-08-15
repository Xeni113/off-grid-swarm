# 07 — Charging Architecture — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/07_charging_architecture.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] repo/BOM · [INFERRED] derived · [PROPOSED] design choice

---

## 1. Charger selection

| Criterion | CN3152 (chosen) | CN3791 (alt) | Notes |
|---|---|---|---|
| Chemistry | LiFePO4, 3.65 V termination | LiFePO4/Li-ion configurable | Repo BOM is CN3152 [VERIFIED] |
| Input range | 4.4–6 V (6 V panel fits) | 4.5–28 V | CN3152 needs the 6.8 V clamp (§08) |
| Topology | Linear (η ≈ 0.62–0.66) | MPPT buck (η ≈ 0.85–0.9) | MPPT recovers +40 % harvest (§05) |
| Charge current | PROG resistor, up to ~500 mA | up to 1 A | Panel limits us to ~330–360 mA anyway |
| Status outputs | CHRG/DONE pins | STAT pins | Neither is wired in firmware V1 (G13 logs ADC-derived state instead) |
| Cost | $1.50 | $2.50 | — |

**Decision: CN3152** — repo-consistent, LiFePO4-tuned, and the panel (not the charger) is the current limit. CN3791 documented as the upgrade path if the G14 monsoon soak shows darker sites than modeled.

---

## 2. Operating point

```
Panel (6 V/2 W) ──[SS34 Schottky]──► CN3152 IN
       Voc ≈ 6.5–7.2 V (cold morning) ── clamped by 6.8 V TVS
       Vmp ≈ 5.5 V, Imp ≈ 0.36 A
       ──► PROG resistor set for ~400 mA target (panel-limited at ~330 mA)
       ──► BAT = 2 × LiFePO4 ∥ (3.2 V nominal)
       ──► termination at 3.65 V
```

| Quantity | Value | Basis |
|---|---|---|
| Charge current set point | ~400 mA (PROG) | [INFERRED — CN3152-class] |
| Actual max charge current | ~330 mA (panel Imp-limited) | [INFERRED] |
| Termination voltage | 3.65 V | [VERIFIED — LiFePO4-tuned] |
| Termination current | C/10 ≈ 40 mA | [INFERRED] |
| Charge efficiency | Vbat/Vin ≈ 3.42/5.5 ≈ 0.62–0.66 | [INFERRED] |
| Night reverse drain | blocked by SS34 Schottky | [PROPOSED] |

---

## 3. Charge phases

1. **Precondition (if cell < ~2.8 V):** trickle until safe — protects a deeply-discharged cell [INFERRED].
2. **CC (constant current):** panel-limited ~330 mA; this is the dominant phase *only* when the pack is depleted (rarely — it floats at full through monsoon).
3. **CV (constant voltage):** hold 3.65 V; current tapers.
4. **Terminate:** current < ~40 mA → done; re-enters on voltage droop.

Because the pack floats at ~full, most of the season is spent in CV/float with negligible current — exactly the regime that keeps LiFePO4 healthy for thousands of cycles.

---

## 4. Integration details

| Item | Design | Notes |
|---|---|---|
| Input protection | SS34 Schottky + 6.8 V TVS clamp | Cold-morning Voc (~7.2 V) must never exceed CN3152 abs-max [INFERRED — verify at G5] |
| Battery path | Charger BAT → battery node → PCM + 3 A fuse → boost | Charger and load share the battery node (load-sharing topology) |
| Status to firmware | Not wired in V1; `isCharging()` = solar ADC > battery ADC + 0.3 V (existing logic) | G13 — optional, log-only |
| Thermal | Charger on deck-side of PCB (hull keeps cells cool); CN3152 derates hot — benign | — |
| Fuse | 3 A inline between pack and boost | Load (peak 120 mA TX) ≪ fuse; probe fault (500 mA PTC) < fuse |

**Load-sharing note:** with charger + load on the same battery node, the panel feeds both simultaneously when sunny — no load-switch topology needed at these currents (peak load 120 mA vs 330 mA charge).

---

## 5. Failure modes & mitigations

| Failure | Effect | Mitigation |
|---|---|---|
| CN3152 input overvoltage (cold Voc) | Charger damage | 6.8 V TVS clamp; verify at G5 |
| PROG solder fault | 0 or max current | Bench verify charge current at G5 |
| Charger IC death | Battery-only operation | 5-month battery reserve absorbs it (FMEA F9) |
| Night reverse drain | Pack drain | SS34 blocking diode |
| Hot enclosure derating | Slower charge | Benign — panel is over-provisioned 8–37× |
| Cell imbalance | Reduced capacity | Parallel pack self-balances; M2 capacity check |

---

## 6. Verdict

The CN3152 + 6 V panel chain is **simpler than the load needs**: the panel is the limiting element (330 mA), the pack floats at full through the season, and even a total charger failure costs nothing for ~5 months. The only hard engineering requirement is the **input clamp** (cold Voc ≤ CN3152 abs-max) — verified at bring-up (G5). Upgrade path: CN3791 MPPT if field data demands it.
