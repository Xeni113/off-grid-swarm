# NEXT 30 DAYS EXECUTION PLAN

**Date:** 2026-08-15
**Purpose:** Convert the current hardware-ready-*as-design* state into hardware-ready-*as-validated*, and execute the first physical field trial.
**Priority rule:** order = engineering impact per day, with procurement and physical measurement leading because they are the binding constraints and the longest lead times.

---

## Planning principles

1. **Procurement starts Day 1.** Nothing else in weeks 2–4 can complete without boards. Lead time (PCB fab, enclosure, solar) is the schedule.
2. **One measurement dominates:** sleep current ≤ 30 µA. Schedule it in Week 1, because every endurance claim and every energy-state decision in the field trial rests on it.
3. **Firmware work that needs no hardware runs in parallel** (FADCR port, ESP-IDF V1 port, encryption) — it cannot wait for boards.
4. **Exit criteria are explicit per week.** No week ends without a verifiable gate.

---

## Week 1 — Unblock the critical path (Days 1–7)

| # | Task | Effort | Dependency | Exit gate |
|---|---|---|---|---|
| 1.1 | **Procure hardware** — 3 node kits + 1 gateway + bench spares per `docs/hardware/02_bill_of_materials.md` (≈$85.50/node 1-off); dual-source long-lead items (solar panel, IP67 enclosure) per `13_manufacturing_plan.md` | 2 d | — | Purchase orders placed; ETA recorded |
| 1.2 | **Bench bring-up rig** — breadboard ESP32-S3 + SX1262 + sensors per `HARDWARE_INTEGRATION_GUIDE.md` wiring tables while PCB fab runs | 2 d | 1.1 (partial kit) | Power rails verified; serial console up |
| 1.3 | **FADCR firmware port** — port `simulation/fadcr.py` routing engine into firmware (ETX cost, link EWMA, route cache, failover, flood fallback); parity harness: same inputs → same route decision as simulation | 4 d | — | FADCR native tests green; parity test 100% |
| 1.4 | **G5 bench tests** (flagged open items) — I2C integrity over 10 m probe cable; JSN-SR04T echo voltage level | 1 d | 1.2 | Both pass or fallback chosen |

**Week 1 gate:** boards ordered, rig powered, FADCR ported and parity-tested, probe-cable risks resolved.

**Why this order:** 1.1 has the longest lead and zero competition for time; 1.3 is the highest-impact software gap that needs no hardware; 1.4 retires the two cheapest-known risks from the sensor stack.

---

## Week 2 — Physical validation begins (Days 8–14)

| # | Task | Effort | Dependency | Exit gate |
|---|---|---|---|---|
| 2.1 | **Sleep current measurement** — HIL item #4 from `TEST_RESULTS.md`: measure deep-sleep current vs 30 µA target; VEXT rail off in sleep, polarity HIGH=ON | 2 d | 1.2 | Measured value recorded; if > target, mitigation selected (cadence, rail surgery) |
| 2.2 | **Radio link bring-up** — first physical TX/RX between two nodes; RSSI/SNR capture; verify payload, forwarding, dedup, hop-limit | 2 d | 1.2 | Two-node link confirmed; RSSI/SNR logged |
| 2.3 | **Sensor validation** — HIL items #2–3: fault-flag behavior on sensor disconnect (dead ultrasonic → `SENSOR_ERROR`, never "dry"); real sample triggers SX1262 TX | 1 d | 1.2 | Checklist passed per `HARDWARE_INTEGRATION_GUIDE.md` |
| 2.4 | **Brownout staging** — HIL items #5–6: battery staged 3.0 V / 2.9 V → CRITICAL / BROWNOUT_GUARD with no reset loop; injected TX failure → in-window retry | 2 d | 1.2 | No reset loop; retry survives |
| 2.5 | **ESP-IDF V1 binary-protocol port** — frames, hop ACK, MIC, anti-replay window persistence (the `SECURITY_GAP_REPORT.md` #1 priority) | 4 d | — | V1 port builds; anti-replay native tests green |

**Week 2 gate:** sleep current measured, first radio link live, brownout staging passes, V1 protocol port compiling.

---

## Week 3 — Security, add-on hardware, endurance (Days 15–21)

| # | Task | Effort | Dependency | Exit gate |
|---|---|---|---|---|
| 3.1 | **Encryption + key management** — **DONE in code 2026-08-17**: RFC 8439 ChaCha20-Poly1305 AEAD + key provisioning (replaces the AES-128/MIC placeholder; `MESH_SECURITY_REPORT.md`). Remaining: bench 2-node encrypted link + forged-frame rejection on silicon | ~1 d | 2.5 | Encrypted link between 2 nodes; forged-frame rejection test |
| 3.1b | **Adaptive LoRa link optimization** — **DONE in code 2026-08-17**: SF/TX-power engine (SAVE/MID/BOOST + hysteresis), airtime model, 61-op sim parity, TX-power apply live (`LINK_ADAPTATION_REPORT.md`). Remaining: bench calibration of RSSI/SNR thresholds; enable `adaptiveSf` only after an SF-coordination policy exists (single-SF RX constraint) | 1 d | 2.5 | Bench link matches engine decisions on live RSSI/SNR |
| 3.2 | **Asset-protection add-on hardware** — enclosure switch, LED, buzzer, GPS receiver (≈$6/node per threat model) onto the bench rig; wire into board rev B spec | 2 d | 1.2, 2.1 | Tamper event triggers forced mesh alert; `BEACON ON/OFF` remote command works |
| 3.3 | **Endurance/soak run** — 72 h soak on battery + solar input: log cadence drift, voltage curve, packet delivery ratio | 3 d | 2.1–2.4 | Soak log vs simulation prediction (digital-twin parity check) |
| 3.4 | **Digital twin calibration** — fit drift coefficient and link-quality curves to soak/radio measurements; update `mesh_simulator.py` defaults | 2 d | 3.3 | Sim predicts measured delivery within tolerance |
| 3.5 | **Beacon power budget** — measure all `recovery_manager` duty-cycle modes; document battery-life impact | 1 d | 3.2 | Budget table added to module README |

**Week 3 gate:** encrypted mesh verified, tamper→alert path proven on real inputs, 72 h soak completed and matched by the digital twin.

---

## Week 4 — Field dry-run, packaging, release (Days 22–30)

| # | Task | Effort | Dependency | Exit gate |
|---|---|---|---|---|
| 4.1 | **Local water trial** — anchor + tether deployment per `ANCHOR_AND_TETHER_DESIGN.md`; buoyancy check per `BUOYANCY_SURVIVAL_ANALYSIS.md` (flooding scenario incl. partial ingress); drift behavior observed | 2 d | 3.3 | Anchor holds; buoyancy margin verified; drift matches model |
| 4.2 | **Failure-injection field test** — theft simulation, anchor failure, drift event, tamper, geofence breach, battery-critical shutdown per `ASSET_PROTECTION_TEST_PLAN.md` | 2 d | 4.1, 3.2 | All 10 campaigns pass or get documented blockers |
| 4.3 | **Field trial protocol dry-run** — one full day of `FIELD_TRIAL_EXECUTION_GUIDE.md`: metrics collection, packet delivery measurement, telemetry validation | 1 d | 4.2 | Trial SOP rehearsed; acceptance criteria confirmed |
| 4.4 | **Release + migration** — tag v1.0 (firmware, simulation, docs); migrate full package into official repo `D:\Projects\OFF-GRID-SWARM` preserving fingerprint/truth files; update `TEST_RESULTS.md` with HIL results | 2 d | all | Tagged release; official repo holds the package |
| 4.5 | **30-day retrospective** — update `FINAL_READINESS_REPORT.md` with measured numbers; re-score categories; freeze Week-5+ plan (Assam site selection, permits, pilot data collection per `RESEARCH_VALIDATION_PLAN.md`) | 1 d | 4.4 | Updated readiness % and v1.1 backlog |

**Week 4 gate:** water trial passed, failure-injection campaigns green, v1.0 tagged and migrated.

---

## Priority ranking (why this order)

1. **Procurement (1.1)** — the only task with lead time measured in weeks; delays cascade into every other gate.
2. **Sleep current (2.1)** — the single number that validates or invalidates the 6-month endurance claim and the entire energy-state design.
3. **FADCR firmware port (1.3)** — highest-impact software gap; zero hardware dependency, so it runs in parallel with procurement.
4. **ESP-IDF V1 port + encryption (2.5, 3.1)** — closes the security gap and the binary-protocol gap; the last big software unknowns.
5. **Sensor/radio/brownout HIL (2.2–2.4)** — retires the remaining physical unknowns cheaply on the bench rig.
6. **Add-on hardware (3.2)** — completes the asset-protection story that the firmware already implements.
7. **Soak + calibration (3.3–3.4)** — converts the digital twin from plausible to calibrated; feeds the publication statistics.
8. **Water trial + field dry-run (4.1–4.3)** — the first true deployment rehearsal; needs everything above.
9. **Release/migration (4.4)** — packaging, not progress, but required for the official repo to become the source of truth.

## Contingencies

- **Sleep current > 150 µA:** stop, rework the power tree (VEXT rail gating, regulator choice per `04_power_architecture.md` alternatives) before any further endurance work. Do not proceed to soak.
- **I2C fails over probe cable:** order I2C extender (P82B715) or move to a two-board sensing node — G5 fallback already documented; sensor fault flags make the failure visible, not silent.
- **Procurement slips > 2 weeks:** shift Week-4 water trial right; keep firmware/security/simulation workstreams moving (they need no hardware).
- **FADCR parity mismatch:** treat simulation as the spec, fix the port; do not tune firmware to pass a test that encodes a sim bug.

## Definition of done for Day 30

- Boards purchased, bench-validated, 6-item HIL sign-off complete (`TEST_RESULTS.md` checklist all green).
- Sleep current measured and documented; 6-month endurance claim either confirmed or re-baselined with numbers.
- Encrypted, V1-protocol mesh running between 2+ physical nodes; tamper → mesh alert proven on real inputs.
- Digital twin calibrated to physical measurements; 72 h soak matched.
- Water trial + failure-injection campaigns green; v1.0 tagged; package migrated to `D:\Projects\OFF-GRID-SWARM`.
