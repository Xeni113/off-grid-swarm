# Buoyancy Survival Analysis — V1 Buoy

**Date:** 2026-08-15
**Purpose:** Prove the buoy floats with margin under the worst realistic loading, and quantify what happens if the deck box floods. Numbers feed `docs/hardware/11_mechanical_enclosure.md` and the deployment BOM.

---

## 1. Load inventory (worst case)

| Item | Mass (kg) |
|---|---|
| HDPE float body (foam-filled, 200 L nominal) | 8.0 |
| Deck box IP68 (electronics, 2 × LiFePO4, PCB, antennas) | 1.6 |
| Solar panel (6 V / 2 W marine PET) + bracket | 0.4 |
| Mast + antennas + cabling | 0.5 |
| Mooring chain leader (on the buoy, not the anchor) | 1.5 |
| Sediment/vegetation fouling allowance (25%) | 3.0 |
| **Total displacement mass** | **15.0 kg** |

## 2. Flotation geometry

- Float body: closed-cell HDPE with rigid polyurethane foam fill.
- Submerged volume needed to float 15.0 kg of fresh water: **15.0 L** (1 L ≈ 1 kg).
- Nominal float volume 200 L → reserve buoyancy = 200 − 15 = **185 L** → **flotation margin 12.3×** by volume.
- If the ENTIRE deck box floods (worst case, +1.6 kg) and 10 L of foam is waterlogged: load 16.6 kg → still floats on 16.6 L — margin unaffected in practical terms.

**Design rule:** the buoy floats with any single compartment flooded. This is the survival requirement; a 200 L body over a 15 kg load gives an order-of-magnitude cushion.

## 3. Foam requirements

- Foam duty: structural + permanent buoyancy (does not de-water).
- Closed-cell polyurethane, density 40–60 kg/m³ (marine two-part).
- Minimum foam volume: 30 L (5 L above the 25 L worst-case flooded-load displacement) → but the body provides ~185 L of trapped-air buoyancy even without foam.
- **Recommendation:** fill ≥ 60% of the internal volume with closed-cell foam (≈ 120 L). Rationale: (a) foam is the buoyancy that survives a hull breach, (b) it stops water sloshing and stabilizes the float, (c) it protects electronics if the deck box floods by reducing the free volume.
- Mass of 120 L foam @ 50 kg/m³ = **6 kg** — accounted for in the body mass above.

## 4. Flooding scenarios

| Scenario | Ingress | Displacement increase | Outcome |
|---|---|---|---|
| Deck box gasket leak (slow) | 1 L | 1 kg | Floats; freeboard drops ~1 cm; RH sensor (BME280) flags ingress (G17) |
| Lid forced open by debris | 5 L | 5 kg | Floats; freeboard drops ~5 cm; tamper flag latched |
| Deck box fully flooded | 12 L | 12 kg | Still floats (16.6 kg total); electronics submerged → death, but the buoy is retrievable |
| Float hull punctured, no foam | 100 L water enters | +100 kg | **Sinks** — this is why foam filling is mandatory, not optional |
| Float hull punctured, foam-filled | <5 L (foam blocks most) | <5 kg | Floats low; survives until retrieval |

## 5. Survivability after partial water ingress

- **With foam (design):** any realistic ingress keeps the buoy afloat and upright. Electronic survival depends on the deck box, not the float; the enclosure's 5-layer waterproofing (`docs/hardware/09_waterproofing.md`) is the actual electronic barrier.
- **Stability:** metacentric height is large (wide HDPE body, low CG from the battery pack in the box bottom) → self-righting under wave action; tilt >30° alarm is genuinely indicative of capsizing, not normal rocking.
- **Freeboard:** at 15 kg load with 200 L body (approximate cylindrical 0.6 m diameter), submerged depth ≈ 0.5 × (15/200) × diameter ≈ 4.5 cm — antenna base stays ~30 cm above water, keeping the SX1262 feed line out of the splash zone.

## 6. Verification (test plan link)

- Float test with staged ballast (0 → 25 kg): freeboard measurement at each step (`ASSET_PROTECTION_TEST_PLAN.md` §8).
- Foam-blockage test: drill a 50 mm hole in a foam-filled sample; measure water uptake over 24 h.
- Ingress test: deck box submerged 1 m for 1 h with RH sensor logging; accept <10% RH rise.

**Conclusion:** the design floats with ≥10× margin, sinks only if both the hull is breached AND the foam fill is omitted, and survives any single-compartment flooding. Foam filling is a manufacturing gate, not a suggestion.
