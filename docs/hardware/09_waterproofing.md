# 09 — Waterproofing Strategy — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/09_waterproofing.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] repo/BOM · [INFERRED] derived · [PROPOSED] design choice

**Mission:** keep the electronics dry through 6 months of monsoon rain, 90 %+ humidity, 10–60 °C thermal cycling, splashing, and immersion events (wave overtopping) — with zero service visits.

---

## 1. Threat model

| Threat | Mechanism | Consequence if unhandled |
|---|---|---|
| Rain / splash | Gland threads, lid gasket, connector seams | Corrosion, short circuit |
| **Immersion** | Wave overtopping, buoy knocked over | Node death |
| **Condensation** | Diurnal thermal cycling: 10–60 °C swings create internal humidity + ΔP ≈ 70 mbar [INFERRED] | PCB moisture, corrosion, shorts |
| Pressure differential | Sealed box "breathes" through the weakest seal on cooling | Water sucked past gaskets |
| Humidity creep | 90 %+ ambient RH, silicone/housing permeation | Slow corrosion |

---

## 2. Defense-in-depth (5 layers)

| Layer | Measure | Role |
|---|---|---|
| 1. Bulk water | IP68 junction box, double-gasket lid, **glands point down**, deck-mounted above waterline | Keeps 99 % of water out |
| 2. Pressure | **Gore IP68 pressure-equalization vent** | Removes the ΔP that drives water past seals; kills condensation driver |
| 3. Humidity | Desiccant packs (2 × 10 g) + conformal coating | Absorbs residual moisture; coating survives it anyway |
| 4. Electronics | Conformal coating (silicone, 25–50 µm), masked connectors | PCB survives splash/condensation even if a seal fails |
| 5. Detection | BME280 cabin RH + temp logged; RH-trend alarm (G17) | Early warning *before* failure — continuous seal health |

---

## 3. Detail design

### 3.1 Enclosure
- **Box:** IP68 150×100×70, double gasket, lid screws torque-spec'd (see §4). Deck-mounted, **lid facing up but fully shaded by the panel bracket** (reduces UV + thermal cycling amplitude).
- **Mounting:** standoffs off the deck with a drip gap; no direct metal-to-metal thermal bridge that could crack the box in heat.

### 3.2 Glands (PG9 ×3: solar, probe, antenna)
- **Nylon** (no corrosion), correct cable-OD match (spec: ±0.5 mm), torqued to manufacturer spec, thread sealant (silicone) on the thread, **all exit downward** — a drip runs away from the box, never toward the lid.
- Strain relief outside the box: cables lashed to deck fittings/mooring so the gland never takes mechanical load.

### 3.3 Pressure-equalization vent (Gore, IP68)
- Mounted on a **vertical face or underside of the box lid**, protected from direct rain; membrane passes air, blocks liquid water (IP68 rated).
- Sizing: box ~1 L air volume, diurnal ΔT 20 °C → ΔP ≈ 70 mbar; a 1-inch vent equalizes this in minutes [INFERRED]. Sealed-box alternative is *rejected*: it would breathe through the weakest seal and suck water.

### 3.4 Desiccant
- 2 × 10 g silica pouches, refreshed at M0/M2; M1 check if accessible. Indicator-type pouches (blue→pink) allow a visual service decision.

### 3.5 Conformal coating
- **Silicone** (better moisture barrier + reworkable) over the whole PCB after assembly/test, **masking**: USB port, probe connector, antenna SMA, test points, JSN-SR04T header.
- Thickness 25–50 µm; UV-inspect for voids. Apply 2 coats, cure 24 h.

### 3.6 Probe (submerged — different regime)
- The probe is *designed* to be wet: gel-filled MS5837-30BA01 (no open port), potted in marine 2-part epoxy, cable gland + adhesive-lined heat-shrink at the pot.
- Pressure rating: 30 bar (300 m) ≫ river depth; the constraint is the *cable* entry seal, not the sensor.
- **Potting test:** dunk 2 h at 1 m before deployment (M0).

### 3.7 Float hull
- Foam-filled HDPE — even a breached hull cannot sink the buoy or flood the deck box above waterline. Deck box is above the flooded volume by construction.

---

## 4. Seal verification (before deployment, M0)

| Test | Method | Pass |
|---|---|---|
| Dunk | 2 h at 1 m depth, box + glands + vent | No water ingress (weigh before/after) |
| Pressure decay | Pressurize to 50 mbar, hold 10 min | < 5 mbar drop (sealed box with vent plugged) |
| Thermal cycle | 10 cycles 10 °C ↔ 60 °C, 2 h dwell, RH instrumented inside | No condensation, RH stays < 70 % |
| Spray | Simulated monsoon spray on lid/glands 30 min | No ingress |
| Field health | BME280 RH + temp in every telemetry packet | RH trend < 80 % sustained; alarm at 85 % (G17) |

**UNKNOWN:** long-term membrane clogging by silt/guano — monitor RH telemetry; mid-season visual check (M1) if accessible.

---

## 5. Verdict

Waterproofing is **defense-in-depth, not a single seal**: even the failure of any one layer (gasket, gland, vent) does not kill the node because the remaining layers (coating, desiccant, detection) carry it to the next service window. The binding tests are the M0 dunk/pressure/thermal gates — cheap, and they catch the seal defects that cause most field failures.
