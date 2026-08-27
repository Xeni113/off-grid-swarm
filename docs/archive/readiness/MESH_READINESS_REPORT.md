# Mesh Readiness Report — Off-Grid Swarm

**Date:** 2026-08-15
**Scope:** Audit of every mesh-layer component against `MESH_PROTOCOL.md` (V1 binary), the JSON prototype firmware, and the digital twin. Verifies what is implemented vs. specified vs. absent.
**Status legend:** ✅ IMPLEMENTED + tested · 🟡 V1-SPECIFIED, not yet in firmware · ❌ ABSENT · 🟢 TWIN-ONLY (digital twin, not firmware)

---

## 1. Component-by-component audit

| Component | Prototype firmware | V1 binary spec | Digital twin | Readiness |
|---|---|---|---|---|
| Packet framing | JSON `{node,seq,hops,...,snd,nh,ct}` — payload encrypted via RFC 8439 ChaCha20-Poly1305 `ct` field (2026-08-17), routing metadata clear | 18 B header + payload + AES-CMAC-64 MIC (older V1 target; superseded by ChaCha20-Poly1305) | dict payload | 🟡 **Spec complete, prototype works, binary pending** |
| Duplicate suppression | 32-slot `(node,seq)` cache, validated | 64-entry origin counter + 32-frame bitmap, 24 h expiry | per-node `seen_cache` | ✅ Implemented & tested (both) |
| Hop limit | 8 (validated), drop at >8 | origin 1..8, decremented by forwarder | 5 (twin default) | ✅ Implemented & tested |
| ACK | ❌ (flood model) | Hop-by-hop ACK, 20–60 ms delay, `ACK_REQ`/`ACK` flags | ❌ (flood model) | 🟡 Spec only |
| Retransmission | In-window TX retry (2 retries) + fresh frame per wake; alarm retried each 30 s cycle | 3 link-layer retries at 300 ms/900 ms/2.7 s + journal | per-report fresh TX | ✅ Prototype-level, 🟡 V1 spec |
| CSMA / CAD | Random backoff only (ALOHA) | CAD + exponential backoff, k=0..4, 5 attempts | collision detection | 🟡 Spec only — **no listen-before-talk in firmware** |
| Route advertisement | ❌ | `ROUTE_ADV` every 10 min + after restart, jittered rebroadcast | FADCR `learn_route` | 🟢 Twin-only, 🟡 V1 spec |
| Route selection | Flood-only | lowest cost → stronger SNR → lower ID; 16-entry cache; 30 min expiry | FADCR `select_route` (cost, RSSI, ID) | 🟢 Twin-only, 🟡 V1 spec |
| Link degradation prediction | ❌ | implied by ETX cost updates | FADCR `predict_degradation_s` (EWMA trend) | 🟢 Twin-only |
| Failover | ❌ | alternate route attempt then journal | FADCR `failover` → flood fallback | 🟢 Twin-only |
| Node discovery | ❌ (implicit in flood) | bounded discovery request for alarms without a route | FADCR flood fallback | 🟡 Spec only |
| Gateway selection | ❌ | lowest-cost route to any known gateway | FADCR route scoring | 🟢 Twin-only |
| Network partition recovery | ❌ | route expiry → re-advertise; alarm journal + delayed retry | expiry + flood fallback in twin | 🟡 Spec only |
| Alarm priority | Alarm cadence 30 s + latch | `ALARM` flag + priority queue (alarm above control) | `alarm` field on packets | ✅ Prototype, 🟡 V1 |
| Duty-cycle budget | ❌ | 1% rolling airtime, radio refuses over-budget TX | airtime now accounted (Semtech formula, sim twin) | 🟡 Spec only — budget *refusal* rule still unimplemented |
| Adaptive link (SF / TX power) | ❌ | SAVE SF7/+14 · MID SF9/+20 · BOOST SF12/+22, hysteresis + anti-oscillation | `simulation/link_adaptation.py` + `firmware/src/link_adaptation.h` (parity-gated) | 🟢 Twin + firmware engine; SF application gated (`adaptiveSf` OFF — single-SF RX constraint), bench validation pending |

---

## 2. What is production-usable today (prototype)

- **Adaptive link optimization** is implemented and verified: deterministic SF/TX-power engine (SAVE/MID/BOOST with hysteresis + anti-oscillation), airtime model, FADCR-ETX feed, TX-power application live, SF application gated behind `adaptiveSf` (default OFF — the SX1262 listens on a single SF, so uncoordinated SF changes would deafen the mesh). 61-op simulator parity + integration + perf — `LINK_ADAPTATION_REPORT.md`.
- **Authenticated encryption** is implemented and verified: RFC 8439 ChaCha20-Poly1305 AEAD on all data/command payloads, AAD over the immutable header, per-origin replay window, no fail-open (plaintext frames rejected when security is enabled). RFC vectors + 39 differential parity cases + tamper/replay tests — `MESH_SECURITY_REPORT.md`.
- **Duplicate suppression and hop bounds** are implemented, validated (malformed frames dropped before routing), and unit-tested — this is the entire flood core.
- **Alarm delivery** is robust: alarm latch survives deep sleep/reset; every 30 s wake emits a fresh alarm frame; forwarding of alarm frames is preserved even at CONSERVE energy.
- **Sender resilience**: failed broadcasts retry in-window; a dead radio degrades to sensing-only instead of killing the node.

## 3. What is specified but must be built for V1 (all in `MESH_PROTOCOL.md`)

1. **Binary framing + MIC** — replace JSON with the 18-byte header, big-endian fields. Note: the MIC/payload-encryption half of this item is already implemented as RFC 8439 ChaCha20-Poly1305 (additive `ct` field, 2026-08-17); the 18-byte binary framing itself remains target design.
2. **Hop-by-hop ACK + retransmit** — the flooding model does not need ACKs; the destination-oriented mesh does. Implementation belongs in the ESP-IDF `mesh_task`.
3. **CAD-based CSMA** — the current random backoff is ALOHA; the SX1262 CAD feature must be used before TX, with exponential backoff (k=0..4) and a 1% duty budget.
4. **ROUTE_ADV + route table + replay window** — gateway advertisements, per-origin counter + bitmap, 24 h expiry.
5. **Partition recovery** — route expiry re-advertisement and the alarm journal (`DELAYED` status bit on next wake).

## 4. FADCR (new, twin-validated)

`simulation/fadcr.py` implements the flood-adaptive routing layer that `MESH_PROTOCOL.md` describes but never fully specified numerically:

- **Cost calculation:** ETX = 1/p_success (EWMA, α=0.2), saturated at 50; route cost = Σ ETX + 0.5·hops.
- **Route scoring:** lower cost → higher RSSI → lower next-hop ID (matches the V1 tie-break order).
- **Degradation prediction:** least-squares trend of the ETX series; predicts seconds to the ETX≥3.0 threshold; returns None when the link is improving.
- **Route cache:** bounded at 16, validity 1800 s, refresh-on-learn, no duplicate next hops.
- **Failover:** next-best alive route; `None` → flood fallback (bounded discovery), which is exactly the V1 alarm behavior.

Assumptions are documented in the module header and must be revisited when real link data exists (α, thresholds, validity, hop penalty). The next engineering step is porting `FadcrRouter` into the ESP-IDF mesh task and feeding it hop-ACK outcomes.

## 5. Known weaknesses (honest list)

1. **No ACK ⇒ no ETX observation in firmware yet** — FADCR in the twin assumes observations exist; the prototype cannot produce them.
2. **Dedup cache is RAM-only** — it does not survive deep sleep; a node that sleeps, wakes, and hears an old frame will re-forward it once (bounded by hop limit). Acceptable for the prototype; the V1 replay window persists counters.
3. **32-slot cache is small** for dense fleets; the V1 64-entry + bitmap design fixes this.
4. **Backoff is millis()-derived** and correlated across nodes on the same uptime — the twin uses proper RNG; firmware should switch to a hardware RNG seed.
5. **The twin's loss model is distance-only**; monsoon vegetation and multipath are not modeled.

## 6. Verdict

| Layer | Readiness |
|---|---|
| Flood core (dedup, hops, validation) | **Deployable for lab/demo** |
| Alarm path (latch, cadence, priority) | **Deployable for lab/demo** |
| Destination-oriented routing + ACK | **V1 binary port required** |
| FADCR cost/degradation/failover | **Validated in twin; firmware port required** |
| CSMA/duty budget | **V1 binary port required** |

**Bottom line:** the mesh is ready to prove delivery (flood) on real hardware today, and the routing layer that a seasonal pilot needs is fully specified and twin-validated, awaiting the ESP-IDF binary-protocol port.
