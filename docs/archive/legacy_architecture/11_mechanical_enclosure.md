# 11 — Mechanical Enclosure Design — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/11_mechanical_enclosure.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] datasheet · [INFERRED] derived · [PROPOSED] design choice

---

## 1. Assembly overview (top to bottom)

```
                 ┌─────────────┐
                 │ whip antenna│  (1–1.5 m, 316 SS spring base)
                 └──────┬──────┘
                        │
              ┌─────────┴─────────┐
              │    panel bracket  │  6 V/2 W marine panel, 15–20° tilt, faces south
              │   (316 SS frame)  │  ~15 cm air gap above deck (cooling + shed)
              └─────────┬─────────┘
              ┌─────────┴─────────┐
              │   IP68 deck box   │  electronics + battery, glands-down
              │   150×100×70      │
              └─────────┬─────────┘
        ┌───────────────┴───────────────┐
        │    HDPE float 300 Ø × 500     │  foam-filled, UV-stabilized
        │    ballast 8–10 kg (hull)     │
        └───────────────┬───────────────┘
                        │  (keel eye / bridle)
              ┌─────────┴─────────┐
              │   swivel ── chain  │  2 m galvanized chain + zinc anode
              └─────────┬─────────┘
                        │  20 mm PP rope, scope ≥ 2.5×
              ┌─────────┴─────────┐
              │   25–50 kg anchor  │  + probe standoff (20–30 cm above bed)
              └───────────────────┘
```

---

## 2. Buoyancy & stability

| Quantity | Value | Basis |
|---|---|---|
| Float volume | π × 0.15² × 0.5 ≈ **35 L** | 300 mm Ø × 500 mm cylinder |
| Max buoyancy | ≈ 35 kg | Fresh water |
| Dry mass (electronics + box + battery + mast + panel) | ≈ 4–5 kg | BOM roll-up [INFERRED] |
| Ballast added | 8–10 kg (lead shot / concrete puck, hull bottom) | Sets waterline + lowers CG |
| Deployed displacement | ≈ 13–15 kg | — |
| Waterline | ~1/3 hull height submerged (≈ 17 cm of 50 cm) | Stable target |
| Metacentric height (GM) | Positive by design — low CG from ballast, wide waterplane | Self-righting [INFERRED — HDPE cylinder + low CG] |
| Freeboard (deck to water) | ≈ 25–33 cm | JSN-SR04T needs 20–40 cm look-down (§12) |

**Failure mode:** even if the hull cracks (debris strike), foam fill keeps the buoy floating and the deck box (above waterline) dry — the node keeps reporting.

---

## 3. Deck box mounting

- Box bolted to a 316 SS deck plate through standoffs (10 mm) — air gap prevents heat soak from deck and water pooling.
- **Glands exit downward** through the box's lower face; cables run along the deck to the mast/panel/probe with strain relief clips.
- Lid screws: 316 SS, thread-locked, torque-spec (typical 1.5–2 N·m for the box class).
- Panel bracket: two 316 SS legs + crossbar, rubber pads at contact; panel bolts through pre-drilled frame with nylon washers.

---

## 4. Mast & antenna

- 1–1.5 m fiberglass/nylon mast (non-conductive — avoids galvanic + lightning coupling), 316 SS spring base (flexes in debris strikes).
- Antenna whip threaded into SMA bulkhead inside box? No — **SMA bulkhead on box wall**, pigtail inside, whip outside on mast top; weather boot over the joint; dielectric grease on threads.
- Mast high enough to clear panel and put antenna ≥ 0.5 m above deck metal.

---

## 5. Ballast & trim

- Ballast: 8–10 kg distributed at hull bottom (below CG); fixed in place with epoxy/foam.
- Trim check at M0: place in water, verify waterline ≈ 1/3 hull height, no list > 3°, antenna vertical.
- **Freeboard budget:** 25–33 cm deck-to-water gives the JSN-SR04T its 20–40 cm look-down window across wave action; if ballast is wrong, trim with ballast, not by moving the sensor.

---

## 6. Thermal design

| Factor | Value | Control |
|---|---|---|
| Air ambient (Assam monsoon) | 25–40 °C | — |
| Deck box in direct sun | up to 60 °C [INFERRED] | Shaded by panel bracket (biggest single lever) |
| Hull/battery compartment | 25–35 °C (water-cooled) | Batteries in hull, not box |
| Electronics operating range | −20 to +60 °C | All parts rated (ESP32-S3 industrial) |
| Thermal cycling amplitude | reduced by shading + water mass | Vent (§09) handles the residual ΔP |

---

## 7. Manufacturing & sourcing (see `13_manufacturing_plan.md`)

| Part | Source | Lead time |
|---|---|---|
| Float hull (HDPE) | Local Assam fabricator (rotomold or drum conversion) | 2–4 weeks |
| Deck plate / panel frame / mast base | Local fabrication (316 SS) | 1–2 weeks |
| IP68 box, glands, vent, desiccant | Standard supply (AliExpress/LCSC-class) | 2–4 weeks |
| Foam fill + ballast | Local | 1 week |
| Assembly | Hand (per `13_manufacturing_plan.md` Phase B/C) | — |

---

## 8. Drawing deliverables (Rev A0)

- `mech_float_buoy_v1.dxf` (float + deck plate bolt pattern) — [PROPOSED, to be generated with the fab order]
- `mech_deck_box.dxf` (gland hole pattern: 3 × PG9 + vent + SMA)
- Assembly torque spec sheet (glands, lid, mast base)

---

## 9. Verdict

The mechanical design is **deliberately low-tech and locally buildable** — a foam-filled HDPE cylinder, an IP68 deck box, a panel bracket, and a mooring kit. Nothing requires tooling or imported marine hardware beyond the box/glands/vent already in the BOM. The engineering content is in the numbers: **35 L buoyancy vs 15 kg displacement (2.3× margin), positive GM, 25–33 cm freeboard tuned to the ultrasonic window, and a shaded deck box.**
