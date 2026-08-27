# Network Mesh Simulator — Off-Grid Swarm (Digital Twin)

This directory contains the discrete-event digital twin for the Off-Grid Swarm mesh: `mesh_simulator.py` (simulator), `fadcr.py` (flood-adaptive dynamic cost routing), and `test_simulator.py` (assert-based suite).

---

## Scenarios

| Scenario | Command | What it models |
|---|---|---|
| Flood (default, legacy demo) | `python mesh_simulator.py` | One-shot flood alert from BB01 floods to the gateway; collisions, backoff, hop limits |
| Sustained | `python mesh_simulator.py --scenario sustained --cycles 288` | Multi-cycle reporting (288 = 1 day @ 5 min): battery depletion, buoy drift under flood current, random node failure, delivery metrics |
| FADCR demo | `python mesh_simulator.py --fadcr-demo` | Route learning, cost-based selection, failover, degradation prediction |

### Node roles
- `BUOY` — drifts with the flood current; leaf sensor source.
- `ANCHOR` — fixed relay (solar router analogue).
- `GATEWAY` — fixed sink; captures payloads, never re-floods.

### Physical models
- **Packet loss:** logistic curve vs distance (2% baseline inside range; rapid rise beyond).
- **Collisions:** a receiver that is transmitting misses an overlapping frame.
- **Energy:** per-TX (0.0067 mAh @ 120 mA × 0.2 s), per-RX (0.0028 mAh), per-minute sleep (0.00025 mAh @ 15 µA) against a 6,400 mAh LiFePO4 pack. Depleted nodes die mid-operation.
- **Drift:** buoys move at `FLOOD_CURRENT_MPS` while the flood window is active; anchors/gateways are fixed.
- **Failure:** `NODE_FAIL_P_CYCLE` per report cycle, plus battery death.

### Determinism
Seeded via `--seed N` (default 42). All scenarios reproduce exactly for a given seed.

---

## FADCR — flood-adaptive dynamic cost routing

`fadcr.py` implements the routing layer specified by `docs/MESH_PROTOCOL.md`:

- **Cost:** ETX = 1/p_success (EWMA α=0.2), saturated at 50; route cost = Σ ETX + 0.5 × hops.
- **Scoring:** lowest cost → higher RSSI → lower next-hop ID.
- **Degradation prediction:** least-squares trend of the ETX series predicts seconds to the ETX ≥ 3.0 threshold.
- **Route cache:** ≤ 16 entries, 1,800 s validity, refreshed on learn.
- **Failover:** next-best alive route; `None` ⇒ flood fallback (bounded discovery).

Assumptions (α, thresholds, validity, hop penalty) are documented in the module header and must be revisited with real link data from field trial T1.

---

## Tests

```bash
python simulation/test_simulator.py
```

127 asserts (as of 2026-08-16; the suite grew from 28 as FADCR Phase 2/3 integration tests were added): FADCR (link quality, degradation prediction, route cache, expiry, failover, cost accumulation, ADV origination/propagation/dedup, route-aware forwarding, failover retry, flood fallback) + digital twin (legacy delivery, sustained metrics, battery depletion, drift, node failure, routing-mode regression). Exit code 0 = all pass.

## Campaign harness (reproducibility)

`campaigns.py` re-runs the FLOOD-vs-FADCR comparison and stress campaigns from a committed harness; outputs land in `simulation/output/`. See `docs/REPRODUCIBILITY_AUDIT.md`.
