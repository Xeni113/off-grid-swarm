# FADCR_FIRMWARE_REPORT — Firmware FADCR Port (Phase 7)

**Date:** 2026-08-17 · **Author:** Lead Routing Engineer / Verification Engineer
**Mission:** port the simulator's FADCR routing into production ESP32 firmware with behavioral parity.
**Parity evidence:** `tests/fadcr_parity/run_parity.py` → **PASS** (simulator drift check + firmware replay of 152 ops).
**Gates:** native **34/34 PASS** · ESP32-S3 build **SUCCESS** · sim **127/127 PASS** · **0 compiler warnings**.

---

## 1. What was implemented

| Component | File | Status |
|---|---|---|
| FADCR router (EWMA link quality, ETX, degradation prediction, route cache, selection, failover, expiry) | `firmware/src/fadcr_router.h` (new, header-only) | [IMPLEMENTED][TESTED] |
| Wire format: `sender`/`nextHop`/`isAdv`/`advCost`/`isRetry` (JSON keys `snd`/`nh`/`adv`/`ac`/`rt`, additive, backward compatible) | `firmware/src/packet_manager.{h,cpp}` | [IMPLEMENTED][TESTED] |
| Routing integration: ADV learning + rebroadcast, directed forwarding, flood fallback, gateway sink semantics | `firmware/src/lora_manager.cpp` | [IMPLEMENTED][TESTED] |
| Config: `fadcrRouting` (default on) + `gatewayRole` (default off), NVS + serial keys `FAD`/`GW` | `firmware/src/config_manager.{h,cpp}`, `telemetry_manager.cpp` | [IMPLEMENTED] |
| Gateway ROUTE_ADV origination (10-min cadence on wake) | `telemetry_manager.cpp::collectAndSend` | [IMPLEMENTED] |
| Tests: 8 new (35 total native incl. parity replay) | `firmware/test/test_native.cpp` | [IMPLEMENTED][TESTED] |
| Parity harness + fixtures (6 scenarios, 152 ops, sim-generated) | `tests/fadcr_parity/` | [IMPLEMENTED][TESTED] |

**Behavioral parity is achieved at the decision level** — the native suite
replays the simulator's exact op sequences and reproduces every selection,
failover, expiry, ETX value, degradation prediction, and route summary
(`test_fadcr_parity_fixtures`). Documented divergences are limited to
firmware-side knowledge horizon / bounded memory (`docs/FADCR_TRACEABILITY.md` §5–6).

## 2. Performance measurements (measured, not estimated)

| Metric | Value | How measured |
|---|---|---|
| `selectRoute` execution time | **59.8 ns/op** (native host, MSVC x64, 100 000 iterations) | `test_fadcr_router_perf` — prints the real value; asserted < 10 µs/op sanity bound |
| Router object footprint | **6 272 B** (`sizeof(FadcrRouter)`) | `test_fadcr_router_perf` print |
| Neighbor table | 16 records × (id 13 B + EWMA history 8×8 B + state) — bounded | compile-time constants |
| Route cache | 4 gateways × 16 routes = 64 routes max | compile-time constants |
| Heap use in the routing path | **none** — fixed arrays in the router; `std::vector`/`std::string` only in the caller-facing alive-list/summary APIs | code inspection (no `new`/`malloc` in `fadcr_router.h`) |

## 3. Firmware image impact (ESP32-S3 build, measured deltas vs pre-FADCR baseline)

| Metric | Baseline (2026-08-17, pre-FADCR) | With FADCR | Delta |
|---|---|---|---|
| RAM | 24 612 B (7.5 %) | 30 924 B (9.4 %) | **+6 312 B** (≈ the router + strings) |
| Flash | 460 225 B (13.8 %) | 466 025 B (13.9 %) | **+5 800 B** |
| Compiler warnings | 0 | 0 | — |

(Also fixed en route: ArduinoJson 7 `containsKey` deprecation warnings in
`packet_manager.cpp` — three pre-existing call sites modernized to `is<T>()`,
behavior verified by the existing rejection tests.)

## 4. Runtime behavior (from the integration test)

- A gateway-originated ROUTE_ADV (cost 0) is learned by a router as
  `cost = adv_cost + local_link_etx + HOP_PENALTY·hops` and rebroadcast once
  with the accumulated cost; duplicates are dropped.
- A router with a learned route stamps the next hop on unstamped/directed-to-it
  data frames (`nextHop = best route`); explicit flood frames (`"FLOOD"`)
  keep flood semantics; frames addressed elsewhere are dropped before dedup.
- A gateway/sink accepts telemetry and never re-floods, and never learns routes.
- Failover is *selection-time*: `selectRoute`/`failover` skip expired routes and
  routes whose next hop is dead; with no viable route the caller falls back to
  flooding (`FLOOD_TAG`), counted in `floodFallbacks()`.
- The 5-minute wake cadence makes the ~60 ns decision and ~40 ms sensor reads
  negligible; the router adds no wake-time blocking.

## 5. Verification gates

| Gate | Result |
|---|---|
| Native unit tests | **34/34 PASS** (27 → 34; +7 FADCR) |
| ESP32-S3 build | **SUCCESS** — RAM 9.4 %, Flash 13.9 %, 0 warnings |
| Simulation suite | **127/127 PASS** (unchanged — no sim regression) |
| Parity gate | `tests/fadcr_parity/run_parity.py` **PASS** |
| No new routing regressions | legacy flood path re-verified byte-compatible (test step 9; existing `test_lora_mesh_deduplication` green) |

## 6. Known limitations / future work

1. **No per-hop ACK** — ETX rises only from missing positive observations;
   transmission-failure observation (`observeLink(neighbor, false, ...)`) is
   ready for an ACK layer (documented divergence, `FADCR_TRACEABILITY.md` §6.3).
2. **Single-gateway routing** — `knownGateway()` is the first gateway learned,
   matching the simulator's `_gateway_ids[0]` for the V1 single-sink topology;
   multi-gateway selection is future work.
3. **ADV cadence on wake** — the gateway originates an ADV on its wake cycle
   when ≥ 10 min elapsed (matches `ROUTE_ADV_PERIOD_MS`); jittered rebroadcast
   backoff in the firmware is the existing 100–500 ms flood backoff.
4. **Field evidence** — route stability under real loss/DR is a HIL/field item
   (`V1_BENCH_PROTOTYPE_PLAN.md`), not a repository item.

## 7. Exit-condition check

| Condition | Status |
|---|---|
| FADCR firmware routing [IMPLEMENTED] | ✅ `fadcr_router.h` + `lora_manager.cpp` |
| Neighbor integration [IMPLEMENTED] | ✅ bounded link table + last-heard aliveness |
| Forwarding integration [IMPLEMENTED] | ✅ directed forwarding + flood fallback + sink semantics |
| Parity tests [IMPLEMENTED] | ✅ `tests/fadcr_parity/` (152-op replay, PASS) |
| Build passes | ✅ ESP32-S3 SUCCESS, 0 warnings |
| Tests pass | ✅ native 34/34 · sim 127/127 |
| No new routing regressions | ✅ legacy flood path unchanged and re-tested |

**FADCR SUCCESSFULLY PORTED TO FIRMWARE** — with behavioral parity to the
simulator proven by replay, and the remaining differences limited to the
honest, documented firmware knowledge horizon. **No deployment/field/hardware
readiness is claimed** — that requires the physical network trials this port
exists to support.
