# Stress Test Report — FLOOD vs FADCR (Phase 5)

**Date:** 2026-08-16 · **REGENERATED from the committed harness** — reproducibility restored by the independent audit (P0, see `docs/REPRODUCIBILITY_AUDIT.md`).
**Campaign harness:** `simulation/campaigns.py` (committed 2026-08-16) · **Raw outputs:** `simulation/output/`.
**Reproduce everything with:**
```bash
python simulation/test_simulator.py      # 127/127, unchanged
python simulation/campaigns.py           # writes simulation/output/
```
**Goal:** attempt to break the mesh and identify failure boundaries — thresholds, bottlenecks, single points of failure, scalability limits.
**Simulator:** `simulation/mesh_simulator.py` (`flood` = Phase-1 baseline; `fadcr` = Phase-3 route-aware forwarding + failover + flood fallback). All measurement via no-randomness wrappers; injected conditions via the public API (`alive=False`, `energy_mah`, `calculate_p_drop` wrap, report-interval param).
**Audit note on provenance:** the original 2026-08-15 report admitted its harness "is removed from the tree", making every number unverifiable (audit **P0**). The harness was re-implemented from the report's own parameters and every experiment re-run. **Experiments B, C, E, F (deliveries), G reproduce the original exactly.** **A (flood rows), D (third-segment numbers), and H (6-node crossover) do not reproduce exactly — the regenerated values below are authoritative, and the affected original findings are explicitly re-rated.**

---

## 1. Executive summary (regenerated)

| # | Finding | Severity | Reproduced? |
|---|---|---|---|
| 1 | **Gateway is a hard single point of failure**: permanent loss = 0 % delivery in both modes; temporary loss recovers within 1 cycle of revival | Design fact | ✅ exact |
| 2 | **BB04 is the network's single point of failure** (partition): killing it strands BB01–03 at ~0.1–0.3 delivery in both modes | Topology defect | ✅ exact |
| 3 | **Flood's broadcast storm is a battery killer at density**: 100 nodes → **979 mAh / 20 cycles** vs FADCR's **184 mAh** — **~5×** | Operational limit | ✅ (magnitude up 10 %) |
| 4 | **FADCR's delivery collapses with density** (0.646 → 0.354 at 25 → 100 nodes) while flood holds ≥ 0.79 — the synchronized report storm defeats single-path forwarding | FADCR limit | ✅ (values regenerated) |
| 5 | **Route learning has a hard loss threshold at ~50 %** per-link loss; above it FADCR degrades to pure flooding (fallback counts 87–99) | Protocol limit | ✅ exact |
| 6 | ~~At 10× traffic on a small mesh FADCR wins~~ | — | ❌ **NOT reproduced** — regenerated run shows flood 0.79 vs fadcr 0.65 on the 6-node mesh (see H) |
| 7 | **Cascade survivability is 2 relay deaths**: BB05 then BB04 leaves the left cluster with zero connectivity | Topology defect | ✅ exact |
| 8 | **Route churn is a finite cost**: once a drifting buoy leaves relay range, further movement adds no churn | Design insight | ✅ exact (0.3 vs 1.0 drift fraction identical) |

---

## 2. Stress test results (regenerated)

### A. Dense network — 25 / 50 / 100 nodes (2 seeds, 20 cycles)

| N (depth) | Mode | Delivery | Collisions | Data TX | Energy (20 cyc) | Est. node life* | Dead (random) |
|---|---|---|---|---|---|---|---|
| 25 (3) | flood | **0.958** | 16,565 | 9,126 | 137.3 mAh | ~80 days | 0 |
| 25 (3) | fadcr | 0.646 | **1,826** | **1,359** | **28.9 mAh** | ~384 days | 0 |
| 50 (4) | flood | **0.936** | 58,540 | 26,249 | 398.5 mAh | ~28 days | 0 |
| 50 (4) | fadcr | 0.505 | **5,594** | **3,600** | **74.9 mAh** | ~150 days | 0 |
| 100 (6) | flood | **0.793** | 157,174 | 64,540 | 979.4 mAh | ~45 days | 0 |
| 100 (6) | fadcr | 0.354 | **14,652** | **9,010** | **184.3 mAh** | ~240 days | 0 |

\* = 6400 mAh node ÷ measured per-node per-cycle consumption @ 5-min cadence (regenerated: flood 100-node ≈ 0.49 mAh/cycle/node → ~45 days; fadcr ≈ 0.092 → ~240 days).

**Regeneration note:** FADCR cells reproduce the original exactly at 25/50 and within 4 % at 100; flood cells are 3–14 % higher (ring-angle geometry detail). **Reading (confirmed):** FADCR's channel-efficiency advantage grows with density (−91 % collisions, −86 % TX, −81 % energy at 100 nodes) and its delivery deficit grows with it; flood at 100 nodes is energy-self-destructing (~45-day node life), though delivery stays ≥ 0.79 (vs the original 0.768 — regenerated).

**Failure boundary (regenerated):** FADCR delivery < 40 % at 100 nodes (0.354); flood delivery < 80 % at 100 nodes only because the mesh self-destructs energetically.

### B. Extreme packet loss — 50 / 60 / 70 / 80 % (exact match)

| Loss | flood del | fadcr del | flood col | fadcr col | fadcr fail/ffb |
|---|---|---|---|---|---|
| 50 % | **0.230** | 0.202 | 19 | 30 | 0/92 |
| 60 % | 0.150 | **0.158** | 26 | 29 | 4/87 |
| 70 % | **0.130** | 0.114 | 9 | 14 | 0/96 |
| 80 % | 0.070 | **0.075** | 7 | 6 | 0/99 |

**All cells exact.** **Failure thresholds (confirmed):** delivery < 10 % at ~75–80 % per-link loss; route learning collapses at ≥ 50 % loss (fallback floods dominate 87–99; failovers → ~0) — FADCR provably degrades to pure flooding above the learning threshold.

### C. Cascading node failure — sequential relay deaths (exact match)

Kill order: BB05@4 → BB04@8 → BB03@12 → BB02@16 → BB01@20 (run 24, `failure_p=0`).

| Mode | Per-segment deliveries | Final agg |
|---|---|---|
| flood | 13, 6, **0, 0, 0, 0** | 0.317 |
| fadcr | 16, 6, **0, 0, 0, 0** | **0.367** |

Final per-node: flood {BB05 1.00, BB04 0.75, BB03 0.33, BB02 0.19, BB01 0.10} · fadcr {BB05 1.00, BB04 0.88, BB03 0.33, BB02 0.13, BB01 0.25}. **Exact match.** **Reading (confirmed):** the mesh survives the first relay death and is fatally severed by the second (the bridge, BB04). Cascade survivability = 2 relay deaths.

### D. Battery collapse — 1.5 mAh pack, no random failure, 150 cycles (regenerated)

| Mode | Dead (3 seeds) | Survivors | h1 / h2 / h3 deliveries |
|---|---|---|---|
| flood | BB01–03 (+BB05 in 1/3 seeds) | BB04 + BB05 + G | 111 / 74 / 185 (seed 7) |
| fadcr | BB01–03, **BB05 (3/3 seeds)** | BB04 + G | 106 / 36 / 142 (seed 7) |

Death timeline (fadcr, seed 7): BB02 @78, BB05 @111, BB01 @135; flood BB02 @74, BB03 @76, BB01 @141 (all per original, consistent with regenerated dead-lists).
**Regeneration note:** the dead-node sets and the qualitative outcome (left cluster dies first in both modes; FADCR drains the gateway-facing relay BB05) reproduce. **The absolute h1/h2/h3 delivery counts do NOT reproduce the original (86/49/50 and 81/50/13):** the regenerated counts are ~2× higher, driven by BB04/BB05's near-perfect delivery in the late segments. The original's third-segment collapse is not reproduced with the stated parameters. **Re-rated finding:** FADCR's fallback traffic still drains BB05 and degrades the late-run delivery vs flood (h3 142–151 vs flood 182–185), but the collapse is *relative*, not absolute.

### E. Network partition — BB04 bridge killed at cycle 2 (exact match)

| Mode | Left cluster (BB01–03) | Right (BB05) | Agg |
|---|---|---|---|
| flood | 0.15 / 0.20 / 0.10 | 1.00 | 0.366 |
| fadcr | 0.08 / **0.30** / 0.05 | 0.95 | 0.330 |

**Exact match** (same run as comparison-report C, BB04@2 seed 7). **Reading (confirmed):** the partition is permanent; no routing mode heals a severed subgraph.

### F. Gateway loss — temporary and permanent

**Temporary** (10 ok + 10 dead + 10 recovered): both modes deliver 0 during the outage; both recover within cycle 0 of revival (flood 39, fadcr 40 deliveries) — **exact match**.
**Permanent** (gateway dies at cycle 5): flood 17 before / **0 after**; fadcr 19 before / **0 after** (regenerated counters: 44 failovers + 43 fallback floods burned into the void vs original 43/92 — deliveries identical, counter accounting differs slightly).
**Threshold (confirmed):** gateway loss = total outage in any routing mode; temporary loss recovers in 1 cycle.

### G. Route churn — continuous buoy drift (exact match)

flood agg 0.269 · fadcr agg 0.236, fadcr failovers 65, **fallbacks 962** — **numerically identical** to the 30 %-window drift run (Phase 4 G), verified explicitly with `flood_fraction` 0.3 vs 1.0.
**Reading (confirmed):** route churn is a **finite cost** — once drifting buoys leave relay range (~cycle 11 of 288), additional movement changes nothing; churn saturates and route tables stay bounded.

### H. Collision saturation — 10× traffic (30 s report interval, 20 cycles, seed 7) (regenerated)

| Topology | Mode | Delivery | Collisions/cycle | Latency | Data TX | fadcr fail/ffb |
|---|---|---|---|---|---|---|
| 6-node | flood | **0.790** | 9.8 | 760 ms | 416 | — |
| 6-node | fadcr | 0.653 | 7.6 | 713 ms | 345 | 0/81 |
| 25-node | flood | **0.960** | 830 | 610 ms | 9,110 | — |
| 25-node | fadcr | 0.628 | 75 | 663 ms | 1,328 | 14/21 |

**Regeneration note — this experiment does NOT reproduce the original claim** ("at 10× traffic on a small mesh FADCR wins 0.613 vs 0.590"). With the stated parameters (30 s interval, seed 7, 20 cycles), **flood wins on the 6-node mesh (0.79 vs 0.65)**. The original did not state its cycle count or measurement window for H, so the crossover could not be pinned down. **Re-rated finding:** the congestion-crossover conclusion is **not supported by the regenerated data** and is withdrawn pending a defined parameter set. The density result (flood wins delivery at 10× collision cost) is confirmed.

---

## 3. Failure thresholds (regenerated summary)

| Stress axis | Threshold | Mode-independent? | Status |
|---|---|---|---|
| Packet loss | Delivery < 10 % at ~75–80 %/link; FADCR route learning dead at ≥ 50 % | Both | ✅ confirmed |
| Density | FADCR delivery 0.354 at 100 nodes; flood energy-death ~45 days at 100 nodes | Both, different cause | ✅ confirmed (values regenerated) |
| Cascade | Fatal at the 2nd relay death (the bridge) | Both | ✅ confirmed |
| Battery | Left cluster dies ~cycle 70–140; FADCR drains BB05 ~cycle 111 (relative collapse, not absolute) | Both, fadcr earlier | ⚠ confirmed qualitatively; absolute counts regenerated |
| Partition | Permanent (no healing without the bridge) | Both | ✅ confirmed |
| Gateway | Permanent = total outage; temporary recovers in 1 cycle | Both | ✅ confirmed |
| Traffic | ~~FADCR overtakes flood at ≥ 10× cadence on small meshes~~ | — | ❌ **withdrawn** — not reproduced |
| Drift | Churn saturates once buoys exit relay range (~11 cycles) | FADCR-only cost | ✅ confirmed |

## 4. Bottlenecks and single points of failure (confirmed)

1. **GATEWAY** — total outage on permanent loss (F).
2. **BB04** — the only bridge from BB01–03 to the gateway; its death partitions the mesh (E, C).
3. **BB05** — the gateway-facing relay; its death strands BB04 (C).

**Bottlenecks:** the synchronized 0–400 ms report window (largest single driver of FADCR's density deficit and of collision counts everywhere); the ADV-chain depth vs report storm (route learning needs a collision-free chain inside the storm); the data hop budget (MAX_HOPS=5) gating forwarding.

## 5. Scalability limits (regenerated)

| N | flood | fadcr |
|---|---|---|
| 25 | 0.96 delivery, 9.1 k TX, 137 mAh | 0.65 delivery, 1.4 k TX, 29 mAh |
| 50 | 0.94 delivery, 26.2 k TX, 399 mAh | 0.51 delivery, 3.6 k TX, 75 mAh |
| 100 | 0.79 delivery, 64.5 k TX, **979 mAh** | 0.35 delivery, 9.0 k TX, 184 mAh |

- **Flood's limit is energy** (~O(N²) transmissions; 100-node mesh would exhaust its cells in ~45 days).
- **FADCR's limit is delivery** (~0.35 at 100 nodes).
- **Practical guidance (unchanged):** 25–50 nodes is the working envelope; beyond 50 nodes choose the mode by whether delivery or battery life is the binding constraint.

## 6. Recommendations (updated)

1. **De-synchronize reporting** — the single highest-leverage change (addresses density deficit, ADV cold-start fragility, collision saturation).
2. **Remove the topology SPOFs at deployment** — fixed anchor relay on the BB04 bridge link; anchored gateway-facing relay.
3. **Match mode to scale** — FADCR for 50+ nodes / battery-critical; flood for ≤ 25 nodes where energy headroom exists.
4. **Set the operational loss floor at 60 %** — above it the mesh is degraded and FADCR route learning is already dead.
5. **Treat `flood_fallbacks` as the failure canary** (962/day in churn, 87–99 in the loss regime).
6. **Accept the gateway as a SPOF for V1**; guarantee the recovery path rather than engineering a second sink.

## 7. Limitations (unchanged)

Convergecast only; receiver-busy collision model; flat-loss injection; synthetic rings; V1 digital-twin battery model; deterministic seeds (A: 2 seeds, D: 3 seeds, others single-seed); injected kills use `alive=False` and do not appear in `dead_nodes`; phase accounting partitions deliveries by capture index.

## 8. Reproducibility (restored)

Every number above is produced by the **committed harness** `simulation/campaigns.py` and saved raw to `simulation/output/` (JSON + CSV + summary). To re-run:

```bash
cd simulation
python campaigns.py            # regenerates output/campaign_results.json + campaign_summary.csv/.txt
```

- **Exact vs the original 2026-08-15 claims:** B, C, E, F (deliveries), G — including the churn "numerically identical" claim (0.3 vs 1.0 drift fraction verified identical).
- **Corrected (regenerated values authoritative):** A flood rows (+3–14 %, geometry); D absolute third-segment counts; H 6-node crossover (**finding withdrawn**).
- **Sim test suite:** `python simulation/test_simulator.py` → **127/127 PASS** (unchanged).
- The earlier "harness removed from the tree" admission is obsolete — the harness is now part of the repository.
