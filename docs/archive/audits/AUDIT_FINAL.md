# AUDIT_FINAL — Repository-Wide Consistency Audit

**Date:** 2026-08-15 · **Mode:** VALIDATION — no files modified by this audit.
> **HISTORICAL SNAPSHOT** — gates/counts herein reflect 2026-08-15 (native 20/20, sim 28 asserts). Current: native **27/27** · sim **127/127** · ESP32 build SUCCESS (RAM 7.5 %, Flash 13.8 %) — see `docs/BLOCKER_STATUS_MATRIX.md` / `TEST_RESULTS.md`.
**Severity:** **P0** = impossible to build · **P1** = architecture contradictions · **P2** = behavior contradictions · **P3** = documentation contradictions.
**Scope:** firmware · simulation · hardware docs · BOM · pin mapping · power management · routing layer · telemetry protocol.

**Gates re-run:** native suite **20/20 PASS** · ESP32-S3 build **PASS** · sim suite **28 asserts PASS** · 9-scenario validation campaign executed (see `SIMULATION_VALIDATION_REPORT.md`).

**Result: 0 P0 · 2 P1 · 6 P2 · 5 P3.**

---

## P0 — impossible to build

**None.** The prior P0/P1 resolution (2026-08-15) removed the two build-blocking contradictions (V0 BOM, solar divider ratio); the ESP32 build passes and the BOM is self-consistent for the V1 base node.

---

## P1 — architecture contradictions

### P1-1 · Firmware readiness claim vs "Arduino JSON code is a prototype, must not be extended"

| Field | Detail |
|---|---|
| **Root cause** | `docs/FIRMWARE_ARCHITECTURE.md` declares: *"Existing Arduino JSON mesh code is a prototype and must not be extended for V1"* (normative V1 = ESP-IDF + binary protocol + MIC + replay cache + CSMA + hop ACK). Yet the entire validated stack — 20 native tests, fault-flag telemetry, asset protection, provisioning — was built and scored **85% firmware readiness** (`FINAL_READINESS_REPORT.md`) on exactly that Arduino prototype. The normative ESP-IDF V1 port does not exist. |
| **Affected files** | `docs/FIRMWARE_ARCHITECTURE.md:3`, `docs/FINAL_READINESS_REPORT.md:152`, `docs/ENGINEERING_MATURITY_REPORT.md` (firmware row), `firmware/src/*` (Arduino JSON implementation) |
| **Evidence** | FIRMWARE_ARCHITECTURE "prototype … must not be extended" vs FINAL_READINESS "firmware readiness 85% — complete, tested (20/20), builds clean"; MESH_READINESS_REPORT lists the ESP-IDF V1 port (frames, MIC, replay, CSMA, hop ACK) as remaining work. |
| **Recommended fix** | Re-score readiness as "prototype (Arduino JSON): 85% · V1 normative (ESP-IDF): ~25% (spec complete, port not started)" and split the roadmap: bench validation on the prototype is legitimate (protocol-agnostic: sensors, power, sleep), but mesh/security validation must wait for the port. |
| **Severity** | P1 — two architecture documents describe different "V1 firmware" without acknowledging the gap. |

### P1-2 · Simulation packet/energy semantics diverge from the firmware model

| Field | Detail |
|---|---|
| **Root cause** | The digital twin models a simplified synchronous mesh (all nodes report in a 400 ms window, no carrier sense, no energy-state cadence); the firmware model is asynchronous (deep-sleep timer wake, energy-classified cadence 5 min/30 s/15 min/1 h, no CSMA in prototype). |
| **Affected files** | `simulation/mesh_simulator.py` (`run_sustained`, `handle_tx_start/rx`, energy constants), `firmware/src/telemetry_manager.cpp` (cadence), `firmware/src/power_manager.h` (energy states) |
| **Evidence** | Sim `REPORT_INTERVAL_MS = 300000` matches firmware default ✓, but: sim `SLEEP_COST = 15 µA` vs hardware target 30 µA; sim `MAX_HOPS = 5` vs firmware header `MESH_MAX_HOPS = 8` vs firmware routing magic `hops >= 5` (`lora_manager.cpp:111`); sim has no CONSERVE/CRITICAL cadence. |
| **Recommended fix** | This is the P2-1 hop-budget fix + a documented "sim = synchronous bound, firmware = asynchronous" caveat in `simulation/README.md`. For V1 river validation, align `MAX_HOPS` to the firmware constant and add an energy-cadence knob. |
| **Severity** | P1 — the twin and the firmware claim to model the same system but produce different end-to-end behavior under load (see campaign). |

---

## P2 — behavior contradictions

### P2-1 · Firmware hop budget: magic number vs declared constant (internal contradiction)

| Field | Detail |
|---|---|
| **Root cause** | `lora_manager.cpp:111` hardcodes `if (packet.hops >= 5)`; `packet_manager.h:27` declares `MESH_MAX_HOPS = 8`; the native test asserts `hops=5` is dropped. Three different "5" vs "8" truths in the firmware itself. |
| **Affected files** | `firmware/src/lora_manager.cpp:111`, `firmware/src/packet_manager.h:27`, `firmware/test/test_native.cpp:595` |
| **Recommended fix** | `if (packet.hops >= MESH_MAX_HOPS)` + update the test; align `simulation/mesh_simulator.py:17` `MAX_HOPS = 8`. |
| **Severity** | P2 — behavior mismatch that changes routing validity. |

### P2-2 · ADC attenuation never set; docs claim 11 dB

| Field | Detail |
|---|---|
| **Root cause** | `power_manager.cpp` calls `analogReadResolution(12)` but never `analogSetPinAttenuation`/`analogSetAttenuation`. The calibrated FSR math (`6.2/4095`, `9.3/4095`) assumes 11 dB attenuation; `03_pcb_block_diagram.md` and `PIN_MAPPING.md` state "11 dB attenuation". If the Arduino core default is not 11 dB, battery/solar readings are wrong and `isCharging()` misbehaves. |
| **Affected files** | `firmware/src/power_manager.cpp` (begin), `docs/hardware/03_pcb_block_diagram.md` §3, `docs/hardware/PIN_MAPPING.md` §3 |
| **Recommended fix** | Set attenuation explicitly in `PowerManager::begin()` (`analogSetPinAttenuation(HAL::BATTERY_ADC, ADC_11db)` etc.) and verify at G5 with a DMM. |
| **Severity** | P2 — depends on an unverified core default; bench-verifiable. |

### P2-3 · Sim energy model ≠ hardware budget (15 µA vs 30 µA; no solar; no energy states)

| Field | Detail |
|---|---|
| **Root cause** | Sim constants were written before the V1 power architecture settled: `SLEEP_COST_MAH_PER_MIN = 0.00025` (15 µA) vs HIG target ≤ 30 µA; linear mAh drain vs firmware voltage-curve %; no solar harvest term; no CONSERVE/CRITICAL cadence. |
| **Affected files** | `simulation/mesh_simulator.py:25-29`, `firmware/src/power_manager.h`, `docs/hardware/04_power_architecture.md` |
| **Evidence** | Campaign long-duration run: 7 days → battery min 98% (≈ 2% drain). Hardware budget: 32 mAh/day → 7 days ≈ 3.5%. Sim is 1.7× optimistic on sleep alone; the difference grows with RX-heavy forwarding. |
| **Recommended fix** | Set sim sleep to the measured bring-up value (30 µA → `0.0005`); document the sim as a no-solar lower bound. |
| **Severity** | P2 — endurance predictions from the twin are optimistic. |

### P2-4 · Sim medium model: synchronized reporting → collision-dominated loss

| Field | Detail |
|---|---|
| **Root cause** | `run_sustained` schedules every node's report in `[t0, t0+400] ms` with no carrier sense; forwarding backoff is 100–500 ms. With ~15 TXs per cycle crammed into ~900 ms, receiver-busy collisions dominate. The model counts receiver-busy only (no concurrent-TX corruption at a third receiver), so it is *optimistic* about collisions. |
| **Affected files** | `simulation/mesh_simulator.py` (sustained scheduler, `handle_rx_packet`) |
| **Evidence** | Campaign: single-hop BB05 = 0.997; 2–4 hop nodes = 0.63–0.74; 2993 collisions / 288 cycles; two static chains at different distances delivered nearly identically (0.675 vs 0.700), proving collisions, not distance, dominate. |
| **Recommended fix** | Either spread report TX over the cycle (staggered cadence, matching the firmware's 5-min wake jitter) or implement carrier-sense backoff per MESH_PROTOCOL §4. Re-run the campaign after. |
| **Severity** | P2 — sim overstates per-hop loss, which hides or exaggerates other effects depending on scenario. |

### P2-5 · Topology single-point-of-failure: BB04 (drifting buoy) is the only clean path for BB02/BB03

| Field | Detail |
|---|---|
| **Root cause** | In the default `NODE_LAYOUT`, mid-chain anchors BB02/BB03 reach the gateway only through BB04→BB05→GATEWAY. BB04 is a BUOY (drifts under flood); the BB03→BB04 link is 806 m = 51.6 % loss (just beyond the 800 m range). |
| **Affected files** | `simulation/mesh_simulator.py` `NODE_LAYOUT` |
| **Evidence** | Campaign flood scenario: BB02 = 0.104, BB03 = 0.083 while BB05 = 1.0. Node-failure scenario (BB02 dead): BB01 collapses to 0.208 because the exposed BB03→BB04 link halves delivery. |
| **Recommended fix** | Re-site the layout: move BB04 closer (or make it an anchor) or add a redundant anchor path (e.g., BB03→BB05). This is a planning input for the field-trial deployment map. |
| **Severity** | P2 — a single drifting node takes out two fixed relays during floods. |

### P2-6 · Flood drift model contradicts the anchor design (0.5 vs 2.5 m/s)

| Field | Detail |
|---|---|
| **Root cause** | Sim `FLOOD_CURRENT_MPS = 0.5`; `ANCHOR_AND_TETHER_DESIGN.md` designs for **2.5 m/s** flood flow. The sim models buoy drift as if the mooring failed at a modest current, 5× below the design case. |
| **Affected files** | `simulation/mesh_simulator.py:24`, `docs/ANCHOR_AND_TETHER_DESIGN.md:23` |
| **Recommended fix** | Parameterize the sim with a 2.5 m/s scenario (drift distance per cycle = 750 m — an unmoored buoy is lost in ~1 cycle) and confirm the intended V1 assumption: *buoys are moored; drift = mooring failure* (then the geofence/threat-model semantics are correct). |
| **Severity** | P2 — two subsystems model different flood physics. |

---

## P3 — documentation contradictions

| # | Finding | Affected files | Evidence / fix |
|---|---|---|---|
| P3-1 | Endurance number mismatch: `docs/hardware/README.md` "175–200 days" vs `06_battery_life.md` "153 derated / 200 nominal" | `docs/hardware/README.md`, `docs/hardware/06_battery_life.md` | 153 < 180: 6-month mandate holds only with solar; fix README to 153/200 + caveat |
| P3-2 | `docs/hardware/README.md` document map missing the 8 integration files (BOM_FINAL, PIN_MAPPING, WIRING_DIAGRAMS, PROCUREMENT, ASSEMBLY, CALIBRATION, both checklists) | `docs/hardware/README.md` | append rows |
| P3-3 | `docs/TEST_COVERAGE_REPORT.md` still reports 10 native tests; actual = 20 | `docs/TEST_COVERAGE_REPORT.md` | update count + asset-protection rows |
| P3-4 | `docs/architecture.md` is V0 (single 3200 mAh cell, "multi-year", 100 kΩ dividers) — no superseded banner | `docs/architecture.md` | banner → V1 package, or update numbers |
| P3-5 | Historical audit docs cite V0 as current (915 MHz antenna, "no provisioning exists", $33.75) | `HARDWARE_SOFTWARE_GAP_ANALYSIS.md`, `REPOSITORY_TRUTH_REPORT.md`, `TARGET_ARCHITECTURE_AUDIT.md` | add "snapshot at <date>" banners |

---

## Consistency confirmed (audit-positive)

- **Pin map** — SPI 8–14, I2C 4/5, ultrasonic 6/7, ADC 1/2 (CH0/CH1), Vext 15: consistent across HAL, `PIN_MAPPING.md`, `WIRING_DIAGRAMS.md`, `03_pcb_block_diagram.md`, HIG §1, `hardware/README.md` (post-2026-08-15 fixes).
- **I2C addresses** — 0x68 / 0x76 / 0x77 everywhere (firmware, PCB doc, PIN_MAPPING, BOM, wiring).
- **Vext polarity** — HIGH=ON everywhere.
- **Battery curve** — 2.8 V (0 %)–3.4 V (100 %) consistent: firmware curve ↔ `06_battery_life.md` ↔ BOM.
- **Energy cadence** — 5 min / 30 s / 15 min / 1 h consistent: `telemetry_manager.cpp` ↔ `POWER_MANAGEMENT.md` (post-P1-3).
- **Frequency** — 865.5 MHz default everywhere post-P1-1.
- **Fault flags** — 0x01 ultrasonic / 0x02 IMU consistent.
- **FADCR ↔ MESH_PROTOCOL** — ETX cost, hop penalty, route expiry (30 min), route-cache bound (16), failover order: spec and implementation agree (campaign scenario 7 PASS).

---

## Bottom line

No build blockers. The two P1 items are **architecture-level framing** (what "V1 firmware" means; how much the twin can validate) that must be resolved before river testing. The six P2 items are concrete, cheap fixes (constants, attenuation, layout) plus one real design input (topology redundancy + TX staggering). The five P3 items are stale-documentation hygiene.
