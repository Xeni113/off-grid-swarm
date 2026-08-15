# 14 — Cost Optimization Plan — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/14_cost_optimization.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] repo/BOM · [INFERRED] derived · [PROPOSED] design choice

---

## 1. Cost position

| Volume | Per-node cost | Basis |
|---|---|---|
| 1-off (proto) | **≈ $85.50** | `02_bill_of_materials.md` — hobby pricing, hand assembly |
| 5-node pilot | **≈ $78** | Bulk on cells/panel/probe, hand assembly |
| 20 units | **≈ $68** | JLCPCB SMT, bulk parts, local float tooling |
| 100 units | **≈ $58** | Volume PCB+SMT, India distributor pricing, float mold |

All values [INFERRED] — verified at each procurement gate.

**Operating cost sanity check:** $85.50 ÷ 183 days ≈ **$0.47/day per monitored site** vs manual gauging (boat + labor per visit) — the node pays for itself in 2–4 visits.

---

## 2. Cost breakdown (1-off, from `02`)

| Subsystem | $ | Share |
|---|---|---|
| Compute & radio | 15.50 | 18 % |
| Power & charging | 17.25 | 20 % |
| Sensors | 15.50 | 18 % |
| Enclosure & mechanical | 20.25 | 24 % |
| Mooring | 12.00 | 14 % |
| Wiring & misc | 3.50 | 4 % |
| **Total** | **85.50** | 100 % |

---

## 3. Optimization levers (ranked by impact / risk)

| # | Lever | Saving/node | Risk | Verdict |
|---|---|---|---|---|
| L1 | **Volume pricing** on cells, panel, probe (India distributors, bulk) | $5–8 @100 | none | **Do** |
| L2 | **JLCPCB SMT assembly** (replaces hand labor) | $5–10 labor | fab lead time | **Do at ≥ 10 qty** |
| L3 | **Local float fabrication** (drum conversion, not purchased buoy) | $4–5 | QC | **Do** (already baseline) |
| L4 | **Site-cast concrete anchors** instead of bought weights | $3–4 | labor at M0 | **Do per site** |
| L5 | Single-cell option for benign, serviceable sites | $5 | halves reserve (123-day) | **Hold** — 6-month mandate needs 2 cells |
| L6 | MPU6050 → LSM6DS3TR-C | $1 | new driver (G17-adjacent) | **Optional** |
| L7 | BME280 → BMP280 | $1 | loses RH ingress warning | **Reject** — RH is a free early-warning sensor |
| L8 | Drop JSN-SR04T (probe-only stage) | $4 | loses overtopping/wave/health + repo driver reuse | **Reject for V1** — redundancy + existing firmware |
| L9 | 2 W → 1 W panel | $2 | less margin on dark weeks | **Reject** — 8× margin is the safety floor |
| L10 | Ship uncoated (no conformal coat) | $1 | field corrosion risk | **Reject** — reliability is the product |
| L11 | Anode/vent/desiccant removal | $3 | corrosion/condensation failures | **Reject** — protection is non-negotiable (§08/§09/§10) |

**Policy: cut cost in manufacturing and procurement (L1–L4), never in reliability or mission sensing (L5–L11 rejected).**

---

## 4. Volume curve build-up

| Cost bucket | 1-off | 5 | 20 | 100 |
|---|---|---|---|---|
| PCB + SMT (module + carrier + radio) | 15.50 | 14.00 | 11.00 | 8.50 |
| Power (cells, charger, boost, panel, protection) | 17.25 | 15.50 | 13.50 | 11.50 |
| Sensors (probe, ultrasonic, IMU, BME280) | 15.50 | 14.00 | 12.50 | 10.50 |
| Enclosure + mechanical | 20.25 | 18.00 | 15.50 | 13.00 |
| Mooring | 12.00 | 10.50 | 9.00 | 8.00 |
| Wiring/misc | 3.50 | 3.00 | 2.50 | 2.00 |
| Assembly (SMT + integration) | 1.50 | 3.00 | 4.00 | 4.50 |
| **Total** | **85.50** | **78.00** | **68.00** | **58.00** |

Note: at 1-off, assembly is mostly hand (cheap in $, expensive in time); SMT pricing kicks in at ≥ 10 qty — hence assembly *rises* with volume until SMT, then falls. [INFERRED]

---

## 5. Procurement strategy

1. **Long-lead first:** probe (7.00), cells (10.00), vent (3.00), SX1262 module (6.00) — order at project start; they are the critical path (13_manufacturing_plan.md).
2. **India sources:** LCSC ships to IN; local distributors for cells/panels cut shipping 20–30 %.
3. **Consolidate:** one BOM line-item per design; buy 10× for the pilot + spares (target 2 spare nodes for the 5-node pilot).
4. **Reuse tooling:** float mold + deck plate jig amortize across volumes — the 100-unit float cost assumes the mold is paid.

---

## 6. Cost-per-metric targets

| Metric | 1-off | 100-off | Improvement |
|---|---|---|---|
| $/node | 85.50 | 58.00 | −32 % |
| $/monitored-site-month | 14.25 | 9.70 | −32 % |
| $/kWh of installed storage | 4.17 | 2.83 | — |
| $/kg of buoyancy | 2.44 | 1.66 | — |

---

## 7. Verdict

The V1 node is **cost-competitive at prototype scale and clearly economical at pilot scale**: ~$78 for a 5-node pilot, ~$58/unit at 100, against a mission (6-month unattended flood stage monitoring per site) that currently costs more than that in boat-and-labor gauge visits. **All major savings come from procurement and manufacturing (L1–L4); the design deliberately spends ~$10/node on protection and reliability (§08–§10) because for an unattended node, a field failure costs a boat trip, not a spare part.**
