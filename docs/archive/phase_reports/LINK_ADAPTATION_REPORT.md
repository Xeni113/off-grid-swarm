# Adaptive LoRa Link Optimization — Implementation Report

**Status: ADAPTIVE LINK OPTIMIZATION IMPLEMENTED (code-verified only)**
**Date: 2026-08-17 · Companion: `tests/link_adaptation_parity/`, `simulation/link_adaptation.py`, `firmware/src/link_adaptation.h`**

This report records what was implemented, how it was verified, and the
measured cost. It claims **no** deployment, field, or hardware readiness:
like the FADCR and security layers, this layer is code-verified against the
simulator and the native/ESP32 builds; the bench 2-node radio test is the
next hardware validation.

---

## 1. What was built

| Component | Location | Role |
|---|---|---|
| Decision engine (source of truth) | `simulation/link_adaptation.py` | Deterministic SF / TX-power selector: hysteresis band + anti-oscillation, airtime model (Semtech AN1200.13). |
| Engine (firmware port) | `firmware/src/link_adaptation.h` | Faithful C++ port; 24 B state, no heap, pure function of (metrics, now_ms). |
| Simulator integration | `simulation/mesh_simulator.py` | `adaptive_link` twin: per-node engine, retry tallies, per-SF airtime + histogram accounting. |
| Firmware integration | `firmware/src/lora_manager.{h,cpp}` | `adaptLinkToHop()` feeds the engine per directed TX and applies the selected operating point; `applyAdaptedRadio()` sets TX power (always) and SF (gated). |
| Config | `firmware/src/config_manager.{h,cpp}` | `linkAdapt` (master, default ON) + `adaptiveSf` (SF gate, default OFF); serial keys `AD` / `ASF`; NVS `lq_adapt` / `adap_sf`. |
| Parity proof | `tests/link_adaptation_parity/` | 13 scenarios, 61 ops; generator computes expected decisions from the sim; native suite replays them against the firmware engine; `run_parity.py` is the executable gate. |
| Sim tests | `simulation/test_simulator.py` | Engine hysteresis, airtime model, healthy-chain twin campaign, default-topology honest boundary. |
| Native tests | `firmware/test/test_native.cpp` | Fixture replay, engine unit, LoRaManager integration (radio apply + gating), perf. |

## 2. The adaptive model

Operating points (SF set {7,9,12}, power set {+14,+20,+22} dBm — from the
repository's field-test template, `field-tests/test_log_template.md`):

| Mode | SF | TX power | When selected |
|---|---|---|---|
| SAVE | 7 | +14 dBm | strong link: RSSI ≥ −100 dBm, SNR ≥ 6 dB, or (≥4 observations and ETX ≤ 1.5) |
| MID | 9 | +20 dBm | nominal (firmware config defaults; nothing strong/weak) |
| BOOST | 12 | +22 dBm | weak link: RSSI < −125 dBm, ETX ≥ 3.0 (FADCR `ETX_DEGRADED`), or any retry |

Anti-oscillation: a target must persist **3 consecutive evaluations** and
**10 minutes** must have elapsed since the last applied change (the first
change after boot is exempt — a cold boot has no history). A reversion to the
current mode resets the persistence counter. `ETX_DEGRADED` (3.0) is the
FADCR constant; the RSSI/SNR/ETX thresholds, hold time, and consecutive
count are design parameters of this mission (no repo policy existed) — their
provenance is documented in the engine's module docstring.

## 3. The single-SF constraint (why SF application is gated)

The SX1262 receiver is configured for **one** spreading factor at a time, so
changing a node's SF changes both its TX and its RX path. In an uncoordinated
single-SF mesh, a node that drops to SF7 can no longer hear SF9 neighbors —
an uncoordinated SF change would *deafen* the mesh. The firmware therefore:

- always applies **TX power** (receiver-agnostic, `adaptiveSf` not needed);
- applies **SF only when `adaptiveSf` is enabled** (default **OFF**) — the
  engine still *selects* both, so the parity surface is complete, but SF
  application awaits a coordination policy (e.g. time-synchronized mode
  changes per `MESH_PROTOCOL.md` rendezvous, or a network-wide config).

This is why the mission's "adaptive SF" is implemented at the engine and
integration level but ships with SF application gated by default.

## 4. Metric feed (honest boundary — no invented metrics)

The engine accepts only metrics that exist in the repository today:
RSSI/SNR (per-frame, `LoRaManager::pollReceive`), ETX (FADCR
`LinkQuality::etx()`), observation count (FADCR history ring), and retries.

- **Simulator twin:** no RF model exists, so the twin feeds ETX + observation
  count + the per-link retry tally and leaves RSSI/SNR at the unknown
  defaults. The channel model (`calculate_p_drop`) is **unchanged** — delivery
  ratios are identical with adaptation on vs off by construction.
- **Firmware:** `adaptLinkToHop()` feeds ETX + observation count for the
  target link; RSSI/SNR stay at the unknown defaults and **retries stay 0**
  until an ACK layer exists (the same documented knowledge horizon as FADCR's
  successes-only ETX — `docs/FADCR_TRACEABILITY.md` §5). The
  `LinkMetrics.retries` field and the BOOST-on-retry rule are ready for that
  layer.

## 5. Measured results (Phase 7 — measurements only)

### 5.1 Simulation (healthy in-range chain, seed 7, 15 cycles, fadcr)

| Metric | Adaptation OFF | Adaptation ON |
|---|---|---|
| Model-computed airtime | 122,810 ms | **50,689 ms** (▼ 59 %) |
| SF histogram | {9: 136} | {7: 116, 9: 20, 12: 0} |
| Delivery ratio | S 0.474 / R1 0.571 / R2 0.733 / R3 1.0 | identical (channel untouched) |
| Adaptation changes | 0 | 4 |

The healthy chain is the designed-benefit case: strong links relax to SF7
(≈⅓ the airtime of SF9 for a 120 B frame) while delivery is bit-identical.

### 5.2 Honest cost boundary (default topology)

On the **default** topology the documented SPOF makes several links genuinely
lossy (BB01/BB02/BB03 deliver 6–10 % of reports), BOOST fires on those links,
and the distance-only channel cannot model the RF benefit of a stronger
modulation — so **airtime increases** there (217,126 ms vs 67,487 ms at
SF9-only). This is the cost side of the same mechanism: adaptation spends
airtime trying to save weak links. The sim test asserts both the benefit
(healthy chain) and the cost (default topology selects both SF7 and SF12)
rather than hiding either. The bench test is the real validation of whether
BOOST actually improves delivery on a weak link.

### 5.3 Firmware (native host + ESP32-S3)

| Measurement | Value |
|---|---|
| `evaluate()` latency (native host, 100k iters) | **4.2 ns/op** (asserted < 10 µs) |
| Engine `sizeof` | **24 B**; per-op metrics `sizeof` 20 B; no heap |
| ESP32-S3 clean build | **SUCCESS, 0 warnings** |
| RAM | 31,380 B (**9.6 %**; +32 B vs security-final gate — the engine + flags) |
| Flash | 479,957 B (**14.4 %**; +1,048 B vs security-final gate) |
| Routing | FADCR parity still PASS (no routing regression); the FADCR decision math was **not** altered |

## 6. Verification gates

| Gate | Result |
|---|---|
| Native suite | **44/44 PASS** (was 40/40; +4: parity replay, engine unit, LoRaManager integration, perf) |
| ESP32-S3 build | **SUCCESS, 0 warnings** |
| Simulator suite | **146/146 PASS** (was 127/127; +19 adaptation tests) |
| Link-adaptation parity | **PASS** (13 scenarios, 61 ops: sim-computed decisions reproduced by firmware) |
| FADCR parity | **PASS** (no routing regression) |
| Security parity | PASS (unchanged — re-run in the final gate) |

## 7. Honest boundaries / next validation

- **No deployment or field readiness is claimed.** The engine and its
  integration are code-verified; RF benefit, real airtime, and the
  single-SF coordination policy require the bench 2-node test
  (`docs/V1_BENCH_PROTOTYPE_PLAN.md`).
- SF application is **gated by default** (`adaptiveSf=false`) — the mesh has
  no SF-coordination policy yet.
- **Retries = 0** in the firmware feed until an ACK layer exists; the BOOST
  rule is ready for it.
- RSSI/SNR are not yet per-link in the firmware feed (they are captured per
  frame but not associated with the target link of a TX); the engine's SAVE
  path therefore relies on ETX + observation count in the firmware twin.
