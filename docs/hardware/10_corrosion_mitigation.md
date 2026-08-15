# 10 — Corrosion Mitigation Strategy — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/10_corrosion_mitigation.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] datasheet · [INFERRED] derived · [PROPOSED] design choice

---

## 1. Environment characterization (Assam flood water)

| Factor | Value | Implication |
|---|---|---|
| Chemistry | Fresh water, pH ~6.5–7.5, low salinity | Lower galvanic driving force than seawater, but still corrosive to steel/Al over 6 months |
| Suspended load | Heavy silt (Brahmaputra) | **Abrasion** is the dominant mechanical corrosion vector |
| Temperature | 25–40 °C water, 10–60 °C air | Faster chemistry at high temp |
| Humidity | 90 %+ RH, 6 months | PCB/connector corrosion if not coated |
| Biology | Biofouling on submerged parts | Slime on probe/cable; not structural |

---

## 2. Material selection policy

| Item | Material | Why | Rejected |
|---|---|---|---|
| Fasteners (all) | **316 SS** (A4) | Freshwater + silt; A2-70 insufficient over 6 months | Brass, zinc-plated steel, Al |
| Float hull | **UV-stabilized HDPE** | Chemically inert, impact-resistant, weldable | Fiberglass (cracks), steel drum (corrodes) |
| Deck box | ABS (IP68 box) | Standard, shaded from UV | Metal box |
| Glands | **Nylon** | No galvanic couple, cheap | Brass |
| Wire | **Tinned copper, marine grade** | Tinned strand resists wicking + corrosion | Bare copper, aluminum |
| Connectors | Gold-plated contacts | Corrosion-free contact interface | Tin/brass contacts |
| Panel frame/brackets | 316 SS or anodized Al | Above-water, low risk either way | Mild steel |
| Probe housing | Epoxy pot + gel-filled sensor | No metallic pressure port to corrode | Brass/steel probe housings |
| Mooring chain | Galvanized steel + **zinc anode** | Chain is sacrificial-zone protected | Stainless chain ($$$, still needs anode) |

**Rule: no dissimilar-metal pair exposed to water without an anode or isolation.** Where SS meets galvanized chain, the chain (anodic) is protected by the zinc anode and the couple is acceptable.

---

## 3. Galvanic protection (the submerged parts)

```
  Mooring chain (galvanized steel) ──► zinc anode (100 g, bolted to chain leader)
        │
        └── every submerged metal connects to the anode
```

- **Anode sizing:** freshwater zinc ~0.3 g/A·yr consumption is pessimistic; a 100 g anode protects a 2 m chain leader for ≈ 1 season [INFERRED]. Replace at M2 (annual).
- **Magnesium alternative:** more effective in fresh water but over-protective (hydrogen gassing on SS) — **zinc chosen** as the conservative, cheap default.
- **Isolation:** swivel (nylon or SS-on-SS with grease) breaks the chain↔buoy galvanic path; buoy fasteners are 316 SS.

---

## 4. PCB & electronics corrosion control

| Vector | Control |
|---|---|
| Condensation | Gore vent + desiccant + **conformal coating** (silicone) — §09 |
| Connector contacts | Gold plating + dielectric grease (silicone grease on SMA, gland threads, probe connector) |
| Solder joints | ENIG finish on PCB; lead-free SAC305 |
| Long-term humidity | Coating is the primary defense; RH telemetry (G17) as the alarm |

**Corrosion of PCB copper under conformal coating is effectively eliminated** at these temperatures; the coating's job is to survive condensation *before* the vent/desiccant fully dry the box.

---

## 5. Lightning / surge as a corrosion-adjacent risk

| Element | Control |
|---|---|
| Panel | Highest conductive object on buoy → **TVS clamp** (P1) + panel ground strap to hull/shield |
| Antenna | TVS at SMA (P7); mast is non-conductive (fiberglass/nylon whip) |
| Grounding | Single-point ground to hull; do not float ground on submerged cable |

If sites are lightning-prone (Assam monsoon is), an optional **mast-top air terminal + down-conductor** is a deployment add-on, not a node change [PROPOSED — site-specific].

---

## 6. Mechanical/abrasion corrosion

| Vector | Control |
|---|---|
| Silt abrasion on mooring | Chain leader (2 m) in the bed-scour zone; rope sheathed at chafe points; **probe held 20–30 cm off the bed** so silt clouds don't abrade it |
| Cable chafe | Probe cable lashed to mooring line (ties every 0.5–1 m) with sacrificial sleeve at the anchor end |
| Panel edge peel | PET laminate bonded with marine adhesive; no exposed cell edge |
| UV on plastics | UV-stabilized HDPE float; deck box shaded |

---

## 7. Inspection schedule (M0/M1/M2 — see `13_manufacturing_plan.md`)

| Check | What to look for | Action |
|---|---|---|
| M0 (commissioning) | Anode installed & bolted, all 316 SS fasteners, grease applied | Fix before deployment |
| M1 (mid-season, optional) | Anode consumption, cable chafe, probe fouling | Replace anode if >50 % consumed |
| M2 (post-monsoon) | Anode consumed → replace; chain wear; connector corrosion; panel edge | Full corrosion service |

---

## 8. Verdict

Corrosion control on the buoy is **three cheap layers**: (1) 316 SS / HDPE / nylon / tinned-copper materials (no vulnerable metal exposed), (2) a zinc anode that takes the hit on the only submerged steel (chain), and (3) conformal coating + grease protecting the electronics. Total corrosion content in the BOM is ≈ $4.50 — **2 % of node cost for the difference between a 6-month deployment and a scrap pile.**
