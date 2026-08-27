# TEST COVERAGE AUDIT — Off-Grid Swarm

**Auditor:** Lead Systems Engineer / Independent Technical Auditor
**Date:** 2026-08-16 · **Method:** all gates re-run in the working tree on 2026-08-16.

---

## 0. Re-verified gate status (fresh runs, this audit)

| Gate | Command | Result (this audit) | Claimed in docs |
|---|---|---|---|
| Sim suite | `python simulation/test_simulator.py` | **127 passed, 0 failed** | TEST_RESULTS.md / sim README / TEST_COVERAGE_REPORT say **28** → [STALE] |
| Native firmware suite | `firmware/build_native/test_native.exe` (MSVC) | **34 Tests, 0 Failures** (20 at audit time → 27 with G16/G17 → 34 with the FADCR port, re-run 2026-08-17) | tests/README.md said **10** → [STALE]; TEST_COVERAGE_REPORT said 10 → [STALE] |
| ESP32-S3 build | `python -m platformio run -e esp32s3-devkitc-1` | **SUCCESS** — RAM 7.5 % (24,444 B), Flash 13.6 % (455,965 B) | TEST_RESULTS / TEST_COVERAGE say RAM 6.5 %/Flash 11 % → [STALE, minor] |
| Determinism | seed 42 sustained run ×2 | byte-identical metrics → **deterministic** | confirmed |
| Flood baseline regression | seed 7, 20 cycles, flood | delivery {BB01 0.35, BB02 0.3, BB03 0.25, BB04 0.95, BB05 1.0}, collisions 99, avg_hops 1.6140350877192982 | byte-identical to the hardcoded assertions in `test_simulator.py` → [VERIFIED] |

---

## 1. Covered modules

### 1.1 Firmware (native Unity suite, `firmware/test/test_native.cpp`, 20 tests)
Packet telemetry round-trip; mesh round-trip; config defaults; battery discharge curve; fault-flag serialization + legacy backward compat; malformed-frame rejection (hop budget / battery / water bound / missing key); config setter validation + alarm latch; energy classification + hysteresis + TX policy; LoRa RX 512 B length guard + RSSI/SNR; mesh dedup + hop limit; NMEA parser (GGA/GLL/RMC + checksum + corrupt/void fix); geofence breach/clear hysteresis + persisted restore; tamper latch + alert types + movement escalation; movement analyzer state machine + thresholds; recovery beacon mode switching + power policy; battery-critical save-state + hibernation gating; neighbor/RSSI history + eviction; command codec (beacon on/off, force TX, ping); config asset-protection keys.

### 1.2 Simulation (`simulation/test_simulator.py`, 127 asserts)
FADCR: ETX learning/saturation, degradation prediction (declining/stable/degraded), route selection/expiry/failover/flood-fallback/refresh, cost accumulation, ADV origination/propagation/dedup/hop-budget, route-aware forwarding on a chain, failover retry, expired-route fallback, no-route flood fallback, single-hop directed delivery, directed-vs-flood comparison. Digital twin: legacy flood delivery, sustained metrics, battery depletion, drift vs anchor fixity, node failure, routing-mode plumbing, flood-baseline regression.

### 1.3 Build gates
ESP32-S3 compile/link (PASS), native compile (PASS), sim smoke (`--scenario sustained --cycles 288` runs, PASS).

---

## 2. Uncovered / untested modules (honest list)

| Area | Evidence of gap | Why it exists |
|---|---|---|
| Hardware-in-loop (HIL) | Zero physical nodes ever built; `TEST_RESULTS.md` lists 6 HIL items as "cannot be truthfully claimed … no ESP32-S3/SX1262 board is attached" | No hardware in environment |
| `TelemetryManager` end-to-end state machine | `TEST_COVERAGE_REPORT.md` §3: needs injectable clock; loop uses `millis()` | Test-hook missing |
| Serial provisioning parser | ESP32-only (`Serial.available()` absent in mock) | Mock limitation |
| Retry journal timing path | Timing-based; needs clock injection | Test-hook missing |
| OTA | No implementation exists | Deferred to ESP-IDF (design-only) |
| Solar harvest / duty-cycle in sim | Energy model has no solar term, no CONSERVE/CRITICAL cadence | Not implemented |
| MS5837 probe + BME280 drivers | No firmware code exists (grep 0 matches) | Gaps G16/G17, planned |
| FADCR in firmware | Zero references in `firmware/` | Sim-only; firmware port is planned (`NEXT_30_DAYS_EXECUTION_PLAN.md` 1.3) |
| Radio sleep before deep sleep | No `sleep()` call on the SX1262 anywhere (grep 0 matches) | Missing — affects power budget (see risk register P1-2) |

---

## 3. Stale tests / stale documentation of tests

| Artifact | Claim | Actual | Class |
|---|---|---|---|
| `TEST_RESULTS.md` | "Simulation suite (28)" | 127 asserts | [STALE] |
| `simulation/README.md` | "28 asserts" | 127 | [STALE] |
| `tests/README.md` | native "10 tests" | 20 | [STALE] |
| `TEST_COVERAGE_REPORT.md` | native 10 / sim 28; RAM 6.5 %/Flash 11 % | 20 / 127; 7.5 %/13.6 %; also missing all 10 asset-protection test rows | [STALE] |
| `SIMULATION_VALIDATION_REPORT.md` | "Baseline: 28 asserts" | 127; also §8 row "FADCR validated standalone, not wired into sim data path" is superseded by the Phase-3 FADCR integration now in the tree | [STALE] |
| `FADCR_FORWARDING_INTEGRATION_PLAN.md` | "simulator was **not** modified" (dated 2026-08-15) | working tree contains the Phase-3 integration (217-line diff on `mesh_simulator.py`, 294 on `test_simulator.py`) | [STALE — plan since executed] |

No *failing* tests exist in the current tree: 127/127 sim, **34/34 native** (20 at audit time → 27 G16/G17 → 34 FADCR port, 2026-08-17), ESP32 build PASS.

---

## 4. Routing verification (Phase 2 requirement)

| Capability | Implemented? | Tested? | Documented? | Where |
|---|---|---|---|---|
| Flood routing | [IMPLEMENTED] | [TESTED] | [DOCUMENTED] | sim `mesh_simulator.py` (flood mode); firmware `lora_manager.cpp` (dedup 32-entry, backoff 100–500 ms) |
| FADCR routing | **[IMPLEMENTED][TESTED]** — sim + **firmware port 2026-08-17** | [TESTED] sim 127/127 + firmware parity replay (152 ops) | [DOCUMENTED] | `simulation/fadcr.py` + `firmware/src/fadcr_router.h` + `tests/fadcr_parity/` |
| Route learning | [IMPLEMENTED] (sim only) | [TESTED] | [DOCUMENTED] | sim `handle_route_adv` → `learn_route`; firmware [MISSING] |
| Advertisements (ROUTE_ADV) | [IMPLEMENTED] (sim only) | [TESTED] | [DOCUMENTED] | sim `schedule_route_advs`; firmware [MISSING] |
| Failover | [IMPLEMENTED] (sim only) | [TESTED] | [DOCUMENTED] | sim `_failover_retry`/`fadcr.failover`; firmware [MISSING] |
| Route aging | [IMPLEMENTED] (sim only, 1800 s validity) | [TESTED] | [DOCUMENTED] | `fadcr.py ROUTE_VALIDITY_S`; firmware [MISSING] |
| Packet forwarding | [IMPLEMENTED] | [TESTED] | [DOCUMENTED] | both layers; firmware hop limit hardcoded **5** |

---

## 5. Simulator model verification (Phase 2 requirement)

| Model | Implemented? | Notes |
|---|---|---|
| Node model | [IMPLEMENTED][TESTED] | Roles BUOY/ANCHOR/GATEWAY, position, alive, energy, seen-cache |
| Battery model | [IMPLEMENTED][TESTED] | Linear mAh drain @ 6400 mAh; **no voltage curve, no solar term, no energy states** (documented limitation) |
| Drift model | [IMPLEMENTED][TESTED] | Buoys drift at **0.5 m/s** during flood window; design current is 2.5 m/s → sim is 5× gentler (documented in `SIMULATION_VALIDATION_REPORT.md` §2.1) |
| Packet model | [IMPLEMENTED][TESTED] | origin/sender/seq/hops/water/battery/alarm + FADCR fields |
| Link model | [IMPLEMENTED][TESTED] | Logistic distance loss (2 % in-range); **collision = receiver-busy only** → optimistic (documented) |
| Failure model | [IMPLEMENTED][TESTED] | Random per-cycle p=0.002 + battery death + API injection (`alive=False`, `energy_mah`) |
| Gateway model | [IMPLEMENTED][TESTED] | Sink capture, no re-flood, ADV origination (FADCR) |

**Missing capabilities:** solar harvest, CONSERVE/CRITICAL energy cadence, carrier sense / CAD, fading & shadowing, jittered report scheduling, downlink/multicast (convergecast only).

---

## 6. Verdict

Software logic coverage is **high and green** (20 native + 127 sim + build gates, all re-verified). The binding gaps are: (a) **zero HIL evidence**, (b) **no firmware for MS5837/BME280/FADCR/OTA/radio-sleep**, and (c) **stale test-count documentation** that overstates/understates the suites (counts drift between 10/20/28/127 across docs). No failing tests exist.
