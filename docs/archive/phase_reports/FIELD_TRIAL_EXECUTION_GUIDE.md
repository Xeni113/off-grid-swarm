# Field Trial Execution Guide — Off-Grid Swarm

**Date:** 2026-08-15
**Goal:** Run controlled field trials that produce the numbers the design currently lacks: real link loss, real battery endurance, real flood telemetry, and recovery behavior. Every metric below maps to an acceptance criterion so a trial is either PASS/FAIL, not "interesting".

---

## 1. Trial tiers

| Tier | Purpose | Duration | Nodes | When |
|---|---|---|---|---|
| T0 Lab | Interface validation (all drivers on silicon) | 1 day | 2–3 + serial gateway | Before any field work (Milestone A) |
| T1 Range | Link characterization in real environment | 1–2 days | 2 + gateway | After T0 |
| T2 Endurance | Battery + solar balance, unattended | 14 days | 3 + gateway | After T1 |
| T3 Flood | Alarm path under staged/real water rise | 3–7 days | 3 + gateway | Before seasonal pilot |
| T4 Pilot | Seasonal validation (pre-production) | 1 monsoon season | 5 + gateway | Phase D of `DEPLOYMENT_ROADMAP.md` |

---

## 2. T1 — Range and link characterization

### Locations (representative Assam conditions)
1. **Open line-of-sight** (riverbank, 500 m–2 km).
2. **Vegetated** (dense monsoon vegetation, wet leaves).
3. **Obstacle** (behind a levee/cutbank, no LOS).
4. **(Optional) Water surface** — buoy-to-buoy with low antennas over water.

### Procedure
- Place gateway; walk the node outward; at each distance record 20 frames: RSSI, SNR, success count.
- Repeat after rain (water vapor + wet foliage) for the same distances.

### Metrics
| Metric | Definition |
|---|---|
| Link loss vs distance | P(drop) per 100 m bin |
| RSSI/SNR floor | dBm / dB at 50% delivery |
| Range at 90% PDR | distance where delivery = 90% |

### Acceptance
- [ ] ≥ 800 m at ≥ 90% PDR LOS (simulator default range).
- [ ] Documented vegetated range (no fixed target — this is the core design unknown, G14).

---

## 3. T2 — Battery endurance

### Setup
- Fresh, calibrated LiFePO4; bench-verified sleep current first (T0).
- Log payloads hourly at the gateway; the payload already carries `battery` %, `solar` mV, `charge`, and `fault`.

### Metrics
| Metric | Definition | Target (V1) |
|---|---|---|
| Measured mAh/day | integration of per-cycle active energy | ≤ 40 mAh/day (32 mAh modeled) |
| Solar yield | panel mV + charge flag over the day | positive net balance across 14 d |
| Battery drift vs model | reported % vs coulomb estimate | within ±5 pts |
| Sleep current | ammeter | ≤ 30 µA |

### Acceptance
- [ ] 14 days unattended, zero reboots (except injected).
- [ ] Battery never below 2.8 V; never below CRITICAL entry (3.0 V) more than 5% of samples.
- [ ] ≥ 95% of expected payloads at the gateway.

---

## 4. T3 — Flood telemetry validation

### Setup
- Nodes along a drain/channel at measured stage references (staff gauge or surveying rod).
- Gateway on high ground; logging continuously.

### Procedure
1. **Staged rise:** block the drain and release water; raise stage through the `THRESH` (default 200 mm) and clear thresholds.
2. **Staged tilt:** tilt a node past 30° (simulate debris impact); restore.

### Metrics
| Metric | Definition | Target |
|---|---|---|
| Alarm latency | threshold breach → alarm frame at gateway | ≤ 30 s |
| Alarm persistence | frames during the whole over-threshold episode | ≥ 1 per 30 s |
| Clear behavior | alarm clears only below threshold (with latch) | hysteresis honored |
| Fault vs flood | sensor-disconnect frames flagged `fault`, not "dry" | 0 misclassified |

### Acceptance
- [ ] Staged rise alarms within 30 s; continuous 30 s cadence while over threshold.
- [ ] After recovery, alarm state clears; latch survives a node power-cycle during the episode.
- [ ] Disconnected-sensor test: gateway log shows fault bit, never a false "dry" reading.

---

## 5. Failure-injection tests (each trial tier)

| Injection | Expected behavior | Pass criteria |
|---|---|---|
| Kill relay node mid-forward | Flood reroutes (multi-path) | Packet still reaches gateway, maybe 1 extra hop |
| Remove antenna (TX fail) | In-window retry logged; node survives | No crash, retry seen, next wake fresh frame |
| Brownout (drop supply to 2.9 V) | BROWNOUT_GUARD: no TX, hourly wake | Node recovers when voltage restored; no reset loop |
| Sensor unplug | `fault` flag set; radio still transmits | Fault visible at gateway |
| Power-cycle mid-alarm | Alarm latch restored from NVS | Alarm frames continue at 30 s cadence |
| Radio jam (continuous TX on channel) | CAD backoff / duty refusal | No crash; node sleeps and retries later |

---

## 6. Data collection discipline

- Every trial produces: raw gateway log (CSV), RSSI/SNR table, battery curve, weather/vegetation notes, photos, and the completed `field-tests/test_log_template.md`.
- Store under `field-tests/trials/T<n>/<date>/`.
- These datasets are the ground truth for `RESEARCH_VALIDATION_PLAN.md` (§3 baselines) and for recalibrating the digital twin (`simulation/mesh_simulator.py` loss model).

---

## 7. Safety and logistics (Assam specifics)

- [ ] Site permission / river-adjacent access before deployment (G15 planning).
- [ ] Regulatory: operate at 865–867 MHz (India SRD band) with the matching antenna — set `FREQ=865.5` and fit the band antenna before any outdoor TX.
- [ ] Buoy trial: mooring + retrieval plan; never deploy unattended buoys without a recovery line.
- [ ] Monsoon seasonality: schedule T2/T3 outside peak flood unless flood telemetry is the explicit goal (then T3 is the season).
