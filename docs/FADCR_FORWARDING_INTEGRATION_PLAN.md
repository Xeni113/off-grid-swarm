# FADCR → Forwarding Integration Plan

**Date:** 2026-08-15 · **Mode:** AUDIT/PLAN ONLY — the simulator was **not** modified.
**Status:** design complete; implementation pending approval. Fixes the audit finding `AUDIT_FINAL.md` P2-4 (collision-bound flooding) and closes the gap noted in `SIMULATION_VALIDATION_REPORT.md` §8 ("FADCR validated standalone, not wired into sim data path").

---

## 1. Architecture plan

### 1.1 Current data path (as-built, `simulation/mesh_simulator.py`)

```
make_packet()          → Packet(origin, sender, seq, hops, water, battery, alarm)
TX_START (handle_tx_start, :276)   → consume energy, seen_cache, schedule TX_DONE
TX_DONE (handle_tx_done, :299)     → BROADCAST: schedule RX_PACKET to EVERY in-range node
RX_PACKET (handle_rx_packet, :319) → dedup → gateway capture OR hop-limit check → backoff → TX_START (re-broadcast)
```

Every node that hears a packet **re-floods it** (bounded only by dedup + `MAX_HOPS=5`). The per-node FADCR router (`SimNode.__init__ :93` → `self.router = FadcrRouter(...)`) is **instantiated but never consulted** in the data path — `grep` confirms zero call sites outside `__init__`. This is the root of the campaign's collision finding (2993 collisions/288 cycles; multi-hop 0.62–0.74 vs single-hop 0.997).

### 1.2 Target data path (route-aware, unicast-on-broadcast)

LoRa is a broadcast medium; the physical propagation **stays broadcast**. Route awareness changes the *accept/re-forward decision* at each receiver, not the radio model:

```
TX_START ──► packet carries intended_next_hop (selected via FADCR) or "FLOOD" flag
TX_DONE        physical broadcast to all in-range nodes (unchanged)
RX_PACKET ──► if packet.next_hop == rx_node_id:  ACCEPT → ETX success → forward/re-route
              elif packet.next_hop == FLOOD:     current flood semantics (fallback path)
              else:                              DROP silently (no re-broadcast)
```

Key principle: **one packet, one forwarder**. A packet is accepted only by its intended next hop; everyone else drops it. This eliminates the redundant re-floods that drive the collision count. Flooding remains as the explicit fallback when no route exists (FADCR `failover() → None` → flood, per `fadcr.py` design comment "with no viable route the caller falls back to flooding").

### 1.3 Two-layer separation

| Layer | Responsibility | Where it lives |
|---|---|---|
| Physical/medium | distance loss, collisions, energy, propagation | `MeshSimulator` (unchanged) |
| Routing | next-hop choice, ETX learning, ROUTE_ADV, failover | `FadcrRouter` (+ new ADV handling in `MeshSimulator`) |

`FadcrRouter` stays **pure** (no sim imports — keeps `test_simulator.py` FADCR unit tests green). The sim owns: scheduling ADVs, mapping delivery outcomes to `observe_link`, selecting the route at TX time, and the flood fallback.

### 1.4 Route advertisement model (per `docs/MESH_PROTOCOL.md` §3)

- **Gateway** originates a `ROUTE_ADV` every `ROUTE_ADV_PERIOD_MS` (10 min, matching MESH_PROTOCOL) and immediately after it comes alive. ADV payload: `{origin_gateway, sender, adv_cost, adv_hops, adv_seq}`. Cost starts at 0, hop count 0.
- **Router reception:** on RX of an ADV from neighbor `S`:
  1. `local_cost = adv_cost + link_etx(S)` (local link ETX added to advertised accumulated cost — the contract already documented in `fadcr.py:161` `learn_route` docstring).
  2. `router.learn_route(gateway=adv.origin, next_hop=S, link_etx=local_cost, now_s, hop_count=adv_hops+1)`.
  3. If `adv_hops < ROUTE_ADV_MAX_HOPS`, rebroadcast the ADV (jittered backoff, `adv_hops+1`, `adv_seq` unchanged) — matching MESH_PROTOCOL "add local link cost, decrement hop limit, rebroadcast with jitter".
- **Expiry/refresh:** `ROUTE_VALIDITY_S = 1800` (30 min) in `fadcr.py:42` is honored by `Route.expired()` and `router.expire_routes()`; ADVs every 10 min keep routes fresh.
- **Energy:** ADV RX costs `RX_COST_MAH`, ADV rebroadcast costs `TX_COST_MAH` — same as data.
- **Dedup:** ADV re-broadcasts are deduped by `(adv_seq, sender)` so the same advertisement doesn't loop (use the existing `seen_cache` semantics).

### 1.5 ETX learning from delivery outcomes

The delivery outcome is already computed in `handle_tx_done` (which receivers actually got the packet, after distance loss + collision). Route-aware version:

- At TX of a data packet with intended next hop `H`:
  - `H` received it (RX_PACKET fired, no collision) → `tx_node.router.observe_link(H, success=True)`
  - `H` missed it (distance drop, or `H` was transmitting → collision) → `observe_link(H, success=False)`
- ADV traffic also observes links (`observe_link(S, adv_received)`), giving routers passive link-quality data between data transmissions.
- This is exactly the FADCR EWMA contract (`fadcr.py:47` `LinkQuality.observe`); no router changes needed.

### 1.6 Failover when the next hop dies

- At TX time the sender asks `router.select_route(gateway, now_s, alive_ids)`.
- **Next hop dead or TX failed** (observed at `handle_tx_done`): retry once via `router.failover(gateway, now_s, alive_ids, current_hop=dead)`.
- **No viable route** (`failover` returns `None`): set `next_hop = FLOOD` — falls back to today's broadcast semantics (bounded by dedup + `MAX_HOPS`). This preserves the guarantee "a node with no route still makes progress."
- **Forwarder death mid-path:** when the intended forwarder's own next hop is gone, it applies the same failover locally (each hop re-routes — per-hop, not source routing).

### 1.7 Backward compatibility / preservation strategy

- `run_sustained(...)` gains a `routing: str = "flood"` parameter. **Default stays `"flood"`** → all 28 existing asserts (including the 10 FADCR unit tests and the 5 digital-twin tests) run the untouched code path.
- The legacy one-shot `run()` (flood demo, :157) is **not touched** — it keeps its current flood semantics.
- FADCR unit tests (`test_link_quality_etx`, `test_degradation_prediction`, `test_route_cache_and_selection`, `test_route_learn_advertisement_cost`, `test_fadcr_demo_runs`) operate on `fadcr.py` directly — zero impact.
- New integration tests opt in with `routing="fadcr"`.
- `Packet` gains optional fields with defaults (`next_hop: Optional[str] = None`, `is_adv: bool = False`) so `to_dict()`/`copy()`/existing construction sites are unaffected.

---

## 2. File-level change list

### 2.1 `simulation/mesh_simulator.py` (primary)

| # | Location | Change |
|---|---|---|
| C1 | `:17` constants block | Add `ROUTE_ADV_PERIOD_MS = 600000` (10 min, MESH_PROTOCOL), `ROUTE_ADV_MAX_HOPS = 8`, `FLOOD_TAG = "FLOOD"` |
| C2 | `:51` `Packet.__init__` | Add `next_hop: Optional[str] = None`, `is_adv: bool = False` (defaults preserve existing construction); extend `copy()` (`:72`) |
| C3 | `:62` `Packet.to_dict` | Add `next_hop` only when set (keeps `json_payload` output backward compatible) |
| C4 | `:77` `SimNode.__init__` | Add `adv_seq = 0` counter; keep `self.router` (already present, :93) |
| C5 | `:125` `MeshSimulator.__init__` | Add `self.routing = "flood"` attribute; add `self.failovers = 0`, `self.flood_fallbacks = 0`, `self.adv_count = 0` counters for metrics |
| C6 | `:184` `run_sustained` | Add `routing: str = "flood"` param; when `"fadcr"`: (a) schedule initial + periodic gateway `ROUTE_ADV` events, (b) pass `routing` through to handlers |
| C7 | `:276` `handle_tx_start` | When fadcr: compute `next_hop = router.select_route(...)` before TX; attach to packet; count a failover selection when it differs from the previous hop |
| C8 | `:299` `handle_tx_done` | After the propagation loop, resolve the delivery outcome for the intended next hop and call `observe_link`; detect dead next hop → one `failover()` retry → else set `FLOOD_TAG` |
| C9 | `:319` `handle_rx_packet` | Branch on `self.routing`: **flood** = current logic unchanged; **fadcr** = accept only if `packet.next_hop == rx_node_id` or `FLOOD_TAG`, else drop silently; ADV frames → route learning + rebroadcast (see §1.4) instead of data forwarding |
| C10 | `:351` hop-limit | Data path keeps `MAX_HOPS`; ADV path uses `ROUTE_ADV_MAX_HOPS` |
| C11 | `:251` `compute_metrics` | Add: per-node routes learned, avg route cost, `failovers`, `flood_fallbacks`, `adv_count` — needed by validation tests |
| C12 | `:408` `main` / CLI | Add `--routing {flood,fadcr}` flag (default `flood`) so the campaign can be re-run both ways |

### 2.2 `simulation/fadcr.py` (minimal)

| # | Location | Change |
|---|---|---|
| C13 | `:161` `learn_route` | **No logic change** — the `link_etx` parameter already encodes "advertised cost + local link ETX" per its docstring. Optional: rename the parameter for clarity (non-breaking) |
| C14 | `:203` `failover` | No change — already returns next-best or `None` (flood signal). Optionally add a `last_rssi` tiebreak note in the docstring |

**Rationale:** all routing intelligence needed already exists and is unit-tested; the integration is a *wiring* task, not a routing-engine change.

### 2.3 `simulation/test_simulator.py` (additive)

| # | Change |
|---|---|
| C15 | Keep all 10 existing tests untouched |
| C16 | Add integration tests (see §4) behind the `routing="fadcr"` opt-in |

### 2.4 No other files

`firmware/`, `docs/`, and the campaign scripts are unaffected by this plan. If the sim's behavior changes materially after integration, `SIMULATION_VALIDATION_REPORT.md` §4 numbers must be re-baselined (expected: collisions drop, multi-hop delivery rises).

---

## 3. Step-by-step implementation plan

**Step 0 — Baseline (0.5 h).** Run `python simulation/test_simulator.py` (28/28) and the 9-scenario campaign; record collision counts as the pre-integration baseline.

**Step 1 — Packet + constants (0.5 h).** C1, C2, C3, C4. Add `next_hop`/`is_adv` fields with defaults and the ADV constants. Verify `test_legacy_flood_demo_delivery` + `test_sustained_metrics` still pass (flood path untouched).

**Step 2 — Routing-mode plumbing (0.5 h).** C5, C6, C12. Add `routing` param, counters, CLI flag. Default `"flood"` — run the suite: must be 28/28 with zero diffs in the flood path.

**Step 3 — Route advertisements (1.5 h).** C9 (ADV branch), C10. Gateway schedules ADV events; routers learn routes and rebroadcast with jitter + dedup. Test in isolation first: a small driver that runs 2 cycles, asserts `BB02.router.routes` is populated with `next_hop` toward the gateway and costs are positive.

**Step 4 — Route-aware data forwarding (1.5 h).** C7, C8, C9 (data branch). TX selects next hop; receivers accept only the intended hop; ETX observation from outcomes. Debug on the 3-node chain (S→R→G): assert delivery ≥ flood-path delivery with collisions near zero.

**Step 5 — Failover + flood fallback (1 h).** C7, C8. Kill the primary next hop mid-run; assert `failover` picks the backup; kill all routes; assert `FLOOD_TAG` fallback still delivers.

**Step 6 — Metrics + tests (1.5 h).** C11, C16. Wire metrics, write the §4 integration tests, run the full suite.

**Step 7 — Campaign re-run + documentation (1 h).** Re-run the 9-scenario campaign with `--routing fadcr`; compare collision counts and multi-hop delivery to Step 0 baseline; update `SIMULATION_VALIDATION_REPORT.md` §4 and note the P2-4 resolution status in `AUDIT_FINAL.md`.

**Total: ≈ 7 h.**

---

## 4. Validation tests required after integration

### 4.1 Regression (must stay green, unchanged)

- All 10 existing `test_simulator.py` tests (FADCR units + digital twin) — flood default guarantees no behavioral change.
- ESP32 firmware build + native suite remain untouched by this plan (firmware is a separate target; the sim change does not affect it).

### 4.2 New integration tests (`routing="fadcr"`)

| # | Test | Assertion | Proves |
|---|---|---|---|
| T1 | `test_fadcr_route_learning` | After ≥ 2 cycles: every non-gateway node has ≥ 1 route to GATEWAY; `routes` entries have `next_hop` that is a live neighbor; cost > 0 | ADV propagation + learn_route wiring (Step 3) |
| T2 | `test_fadcr_unicast_not_flood` | With fadcr, total `TX_START` events for one report < flood-path count (no redundant re-flood); `hop_drops` ≈ 0 | One-packet-one-forwarder (Step 4) |
| T3 | `test_fadcr_delivery_not_worse` | Per-origin delivery with fadcr ≥ flood delivery on the same seed/layout | Route-aware forwarding is not lossier (Step 4) |
| T4 | `test_fadcr_collisions_drop` | `collisions(fadcr) < collisions(flood)` on the 6-node default layout | Fixes P2-4 root cause (Step 4) |
| T5 | `test_fadcr_etx_learned` | After N cycles on a lossy link (range-edge), `link_etx` of that neighbor rises above a healthy link's ETX | Delivery-outcome → `observe_link` wiring (Step 4) |
| T6 | `test_fadcr_failover_dead_hop` | Kill primary next hop mid-run → delivery continues via backup; `failovers` counter ≥ 1 | Failover path (Step 5) |
| T7 | `test_fadcr_flood_fallback` | Node with no route still delivers (uses `FLOOD_TAG`); `flood_fallbacks` ≥ 1 | Graceful degradation (Step 5) |
| T8 | `test_fadcr_adv_expiry_refresh` | Run > 30 sim-minutes: routes re-learned before `ROUTE_VALIDITY_S` expiry; no stale-route delivery | ADV cadence vs expiry (Step 3) |
| T9 | `test_fadcr_determinism` | Same seed + fadcr → identical metrics across two runs | Seeded-RNG discipline preserved |
| T10 | `test_fadcr_gateway_adv_on_alive` | Gateway schedules its first ADV at t≈0 and periodically after recovery | Gateway advertisement model (§1.4) |

### 4.3 Campaign-level validation (re-run after Step 7)

- 9-scenario campaign with `--routing fadcr`; pass criteria: S1/S3/S8 multi-hop delivery ≥ 0.9 (was 0.62–0.74), S6 distinguishes distance loss (in-range ≫ marginal), S2/S2b topology chokepoint still observable (it is a *layout* defect, not a forwarding defect — FADCR should not mask it).
- Full sim suite: existing 28 + new ~10 integration tests, all green.

### 4.4 Acceptance criteria (definition of done)

1. `python simulation/test_simulator.py` → 0 failures (old + new).
2. Flood default produces byte-identical metrics to pre-change baseline (regression guard).
3. Fadcr mode: collisions down, multi-hop delivery up, ETX tracks link quality, failover + flood fallback both exercised.
4. Campaign S1/S3/S8 meet the ≥ 0.9 multi-hop criterion in fadcr mode.
5. No change to `fadcr.py` routing logic (only optional docstring/rename); no firmware changes.

---

## 5. Risks & open questions

| Risk / question | Impact | Mitigation |
|---|---|---|
| Route-learning cold start: first ADV hop has no ETX history (`link_etx` = `ETX_MAX` until observed) | First cycles may flood-fallback | Acceptable (flood is the designed fallback); pre-seed ADV with optimistic `p_success=1.0` start (already the `LinkQuality` default) |
| ADV traffic adds energy load not in the hardware budget | Sim endurance numbers shift slightly | Re-run scenario 8; document ADV energy in `SIMULATION_VALIDATION_REPORT.md`; ADV is 1 frame/10 min ≈ negligible vs 5-min data |
| `run()` legacy demo and `run_sustained` drift apart in behavior | Confusion | Document explicitly: `run()` = legacy flood demo (frozen); `run_sustained` is the live twin |
| Whether FADCR should also gate the *firmware* port | Out of sim scope | This plan is sim-only; firmware FADCR port remains `AUDIT_FINAL.md` P1-1/P2-1 scope |
| Should `select_route` be called per hop or source-routed? | Architecture choice | This plan: **per-hop** (each forwarder re-selects), matching MESH_PROTOCOL destination-oriented forwarding |

---

## 6. Summary

The integration is a **wiring task**: `FadcrRouter` already provides link ETX, route learning, selection, failover, and flood-fallback — all unit-tested. What's missing is the sim-side glue: a routing-mode parameter (default `flood` preserves every existing test), ADV scheduling/processing, next-hop attachment at TX, accept/drop at RX, and outcome→ETX observation. Estimated **7 h** including tests and a campaign re-baseline, with the headline expected result of resolving the P2-4 collision finding (multi-hop delivery 0.62–0.74 → ≥ 0.9).
