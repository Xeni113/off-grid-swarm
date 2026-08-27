# Engineering Maturity Report — Off-Grid Swarm Mesh "Buoy-Bots"

**Date:** 2026-08-15
**Scope:** Full-repository maturity assessment of every engineering subsystem, performed before hardware procurement.
**Method:** Source-level audit of `firmware/`, `simulation/`, `docs/`, `hardware/`, `research/`, `field-tests/`; live verification: MSVC native suite (10/10 PASS), ESP32-S3 PlatformIO build (PASS), simulation suite (28/28 PASS), sustained-scenario run.
**Evidence tags:** [VERIFIED] = live build/test or code-confirmed · [INFERRED] = derived logically · [UNKNOWN] = not determinable from the repository.

---

## 1. Executive summary

The repository is no longer a set of independent artifacts: it is a **coherent, buildable, testable system** in which the three verification loops (firmware native tests, ESP32 target build, digital-twin simulation) all pass. This turn closed the highest-impact engineering gaps identified by the earlier audits (G1, G4, G6, G7, G9, G10, G11-partial) and added the FADCR routing engine, energy-aware scheduling, and a role/energy/drift/failure digital twin.

**What changed in this pass (all [VERIFIED]):**

| Area | Change | Where |
|---|---|---|
| Firmware build | Both targets green: `pio run -e esp32s3-devkitc-1` PASS; MSVC native suite 10/10 | `firmware/` |
| Telemetry schema | Added `fault` bitmask, `solar` mV, `charge` flag — backward compatible (absent = healthy) | `packet_manager.{h,cpp}` |
| Packet validation | Hop budget, water/stage, battery %, temperature, tilt, solar plausibility bounds; malformed frames dropped pre-routing | `packet_manager.cpp` |
| Sensor faults | Per-sensor `FAULT_SENSOR`/`FAULT_IMU` flags instead of a single opaque error; a dead ultrasonic now reads "sensor error", never "dry" | `sensor_manager.{h,cpp}` |
| Energy classification | `HEALTHY/CONSERVE/CRITICAL/BROWNOUT_GUARD` with hysteresis, median-filtered ADC, TX/forwarding gating | `power_manager.{h,cpp}` |
| Deep sleep | Wired into the state machine: post-TX RX window (3 s) then `enterDeepSleep()` until next interval; energy-aware cadence (5 min / 30 s / 15 min / 1 h) | `telemetry_manager.cpp` |
| Alarm persistence | `ALARM` latched across deep sleep/reset via NVS | `config_manager.{h,cpp}` |
| Recovery | Init failure no longer `while(true)` bricks — deep-sleep retry loop; radio failure degrades to sensing-only | `main.cpp`, `telemetry_manager.cpp` |
| Provisioning | Serial command parser: `NODE/FREQ/TX/ALARM/THRESH/PWR/SF/SIM/SAVE/STATUS/RESET` | `telemetry_manager.cpp` |
| Radio hardening | 512 B frame-length guard, heap-free RX path | `lora_manager.cpp` |
| Mesh/security | Packet validation + length guard + alarm-frame forwarding policy at CONSERVE | `lora_manager.cpp`, `telemetry_manager.cpp` |
| Vext polarity | Resolved to **HIGH=ON** everywhere; `hardware/archive/README_V0.md` circuit corrected with inverter stage | `hardware/archive/README_V0.md` |
| Digital twin | Buoy/anchor/gateway roles, battery energy model, drift/flood-current, random failure, sustained multi-cycle scenarios with delivery metrics | `simulation/mesh_simulator.py` |
| FADCR | New routing engine: ETX link scoring, degradation prediction, route cache, failover, flood fallback | `simulation/fadcr.py` |
| Test suite | Native 5 → **10**, simulation 0 → **28**; MSVC runner script for hosts without gcc | `firmware/test/`, `simulation/test_simulator.py` |

---

## 2. Subsystem maturity matrix

| # | Subsystem | Maturity (0–5) | Verdict |
|---|---|---|---|
| 1 | Firmware core/architecture | 3.5 | Buildable, modular, testable; V1 target is ESP-IDF (Arduino is prototype) |
| 2 | Mesh networking | 3.0 | Flood + dedup + hop limit real and tested; unicast ACK/retry is V1-binary-only |
| 3 | Routing (FADCR) | 2.5 | Engine implemented + tested in the digital twin; not yet in firmware (V1 binary) |
| 4 | Security | 1.5 | Validation + length guards in; crypto/Auth (MIC, replay window, keys) is V1-binary-only |
| 5 | OTA | 1.0 | Fully specified (docs); zero implementation (correctly deferred to ESP-IDF) |
| 6 | Power | 3.0 | Energy model, classification, sleep scheduling implemented; hardware measurement pending |
| 7 | Sensors | 3.0 | Fault-flagged drivers; real silicon verification pending (G5) |
| 8 | GPS | 0.5 | Optional V1.1 add-on; **driver shipped** (NMEA parser + gps_interface + geofence), hardware not in V1 BOM |
| 9 | Simulation | 4.0 | Digital twin runs, measures, fails nodes; energy/drift/failure modeled |
| 10 | Testing | 3.5 | 10 native + 28 simulation asserts, both targets build; HIL missing (no hardware) |
| 11 | Research | 3.0 | Protocol evaluation solid; no field/measurement datasets yet |
| 12 | Deployment | 1.5 | Procedures defined (field-tests + this package); zero field results |

---

## 3. Subsystem detail — maturity, gaps, risks, blockers, next action

### 3.1 Firmware — 3.5/5
- **Present:** 6-module manager architecture; unique per-node ID from eFuse MAC; NVS config; fault-flagged telemetry; energy classification with hysteresis; deep-sleep scheduling; serial provisioning; in-window TX retry; degraded sensing-only mode.
- **Missing:** ESP-IDF (FreeRTOS) target per `FIRMWARE_ARCHITECTURE.md` (the current Arduino build is the prototype harness); task-level watchdog enforcement; retained-state RTC journal; NVS-backed outbound journal for cross-sleep alarm retries.
- **Risks:** millis() rollover (~49.7 d) in interval arithmetic — `now - _lastTxTimeMs` is rollover-safe as unsigned subtraction, but timestamps in payloads are uptime-seconds and will wrap; document + fix before long deployments.
- **Blockers:** none software-side. Hardware: unassembled (G5).
- **Next action:** build the ESP-IDF port against the V1 binary protocol; add watchdog + RTC crash counters.

### 3.2 Mesh networking — 3.0/5
- **Present:** flood broadcast, 32-slot dedup, hop limit 8 (validated), backoff, CONSERVE alarm-only forwarding, frame-length guard.
- **Missing (all specified in `MESH_PROTOCOL.md`, implemented only in the V1 binary design):** hop-by-hop ACK, retransmit with exponential backoff, per-origin counter + 32-frame bitmap replay cache, ROUTE_ADV propagation, destination-oriented unicast.
- **Risks:** ALOHA-style collisions at fleet scale (simulated: 52 collisions / 10 cycles in the sustained run); dedup cache (32) is small for dense deployments.
- **Next action:** implement the V1 binary frames + hop ACK in the ESP-IDF port; validate against the digital twin before hardware.

### 3.3 Routing (FADCR) — 3.5/5 (firmware port landed 2026-08-17)
- **Present:** ETX link scoring (EWMA), degradation trend prediction, bounded route cache (16), cost-based selection with tie-breaks, failover + flood fallback; all unit-tested (28/28 includes FADCR). **Firmware port landed 2026-08-17:** `firmware/src/fadcr_router.h` (pure C++, fixed arrays, no heap in the data path) wired through `lora_manager.cpp` (ROUTE_ADV learning/rebroadcast, directed forwarding, flood fallback, sink semantics); **simulator parity proven by 152-op replay** (`tests/fadcr_parity/`, `run_parity.py` PASS); native 34/34, ESP32 SUCCESS.
- **Missing:** ACK-based ETX failure observation (prototype has no link-layer ACK; successes-only observation is a documented knowledge-horizon divergence — `FADCR_TRACEABILITY.md` §6); field validation (HIL).
- **Assumptions documented:** EWMA α=0.2, ETX saturation 50, degraded at ETX≥3, route validity 1800 s, hop penalty 0.5 (see `simulation/fadcr.py` header).
- **Next action:** bench 2-node link test to validate ETX/failover on silicon; then feed hop-ACK outcomes when an ACK layer lands.

### 3.4 Security — 3.5/5 (updated 2026-08-17)
- **Present:** frame length guard, telemetry plausibility validation, provisioning that cannot enable fabrication silently (SIM command is explicit), and the **mesh security layer**: RFC 8439 ChaCha20-Poly1305 authenticated encryption for all mesh traffic (additive `ct` field), AAD over the immutable frame header, per-origin replay window with failover-retry exemption, command envelope authentication with monotonic nonce, network-id in the nonce, 64-hex key provisioning over serial. Verified: RFC vectors, 39 differential parity cases, tamper/replay rejection, 40/40 native tests, ESP32 build 0 warnings — `MESH_SECURITY_REPORT.md`.
- **Superseded spec text:** the older V1 target design (AES-CMAC-64 MIC + optional AES-CTR) in `MESH_PROTOCOL.md`/`SECURITY_GAP_REPORT.md` was replaced by the mission-mandated ChaCha20-Poly1305; see the spec change record in `MESH_SECURITY_REPORT.md` §2.
- **Still missing:** command expiry timestamps, secure boot, replay-window persistence across reboot, HIL radio-path verification.
- **Next action:** bench 2-node encrypted link test (encrypted TX/RX + forged-frame rejection on silicon).

### 3.5 OTA — 1.0/5
- **Present:** complete normative spec (`OTA_UPDATE_STRATEGY.md`): signed CBOR manifest, A/B slots, resumable chunk bitmap, energy gates, rollback.
- **Missing:** all implementation (correctly deferred to the ESP-IDF build with secure boot).
- **Next action:** implement only after the ESP-IDF port lands; keep the spec frozen.

### 3.6 Power — 3.0/5
- **Present:** 4-level energy classification with hysteresis; median-filtered battery ADC; energy-gated TX/forwarding; deep sleep after RX window; alarm cadence preserved at CONSERVE.
- **Missing:** measured sleep/active current (target ≤30 µA — no hardware); solar trend relax of CONSERVE (spec'd, not implemented); charger status pin.
- **Risks:** ADC divider tolerances uncalibrated; Vext polarity fixed in docs but unverified on silicon.
- **Next action:** hardware bring-up measurement (G5/G9), then calibrate the battery curve.

### 3.7 Sensors — 3.0/5
- **Present:** JSN-SR04T + MPU6050 drivers with per-sensor fault flags; error ≠ "no flood"; plausibility validation.
- **Missing (2026-08-17 update):** the G16/G17 probe/baro drivers and explicit `Wire.begin()` are **now implemented** (`SENSOR_IMPLEMENTATION_REPORT.md`); remaining: ultrasonic echo level-shift verification and all physical measurements (HIL).
- **Risks:** I2C hang without task watchdog; echo 5 V vs 3.3 V unknown.
- **Next action:** explicit I2C init + watchdog; bench-verify echo level at G5.

### 3.8 GPS — 0.5/5
- **Optional V1.1 add-on — driver shipped, hardware not in V1 BOM.** The asset-protection phase added a full NMEA parser, `gps_interface` (UART1, pins 47/48), and a geofence manager that consumes fixes; without hardware fitted the geofence reports UNKNOWN and theft/drift detection falls back to IMU + neighbor/RSSI evidence (`docs/HARDWARE_INTEGRATION_GUIDE.md` §4). V1 buoy position is still inferred from stage + drift models. Future: add a low-power GPS (e.g. u-blox CAM-M8Q) as the V1.1 line item.

### 3.9 Simulation — 4.0/5
- **Present:** one-shot flood demo (legacy) + sustained scenario (energy, drift, failure, delivery metrics); roles; deterministic seeds; FADCR demo; **146 asserts** (suite grew from 28 with FADCR Phase-2/3, mesh security, and adaptive-link integration; re-run 2026-08-17). SF/BW **airtime is now modeled** (Semtech AN1200.13 formula + per-SF accounting in `simulation/link_adaptation.py` and the adaptive-link twin) — this closes the "SF/BW airtime" half of the old gap (`docs/LINK_ADAPTATION_REPORT.md`).
- **Missing:** correlated shadowing/fading (distance-only loss), a duty-cycle *budget enforcement* model (airtime is now accounted, the budget refusal rule is not yet modeled), solar harvest model, terrain/vegetation attenuation.
- **Next action:** add solar harvest + duty-cycle budget enforcement so the twin can predict mAh/day vs. the power docs.

### 3.10 Testing — 3.5/5
- **Present:** 10 native unit tests (packet codec, fault flags, validation rejection, config setters, energy classification, dedup, RX guard); 28 simulation asserts; ESP32 build gate; MSVC runner for gcc-less hosts.
- **Missing:** HIL tests (sleep current, DIO1 wake, radio reset recovery, brownout) — impossible without hardware; OTA test matrix; long-run soak harness.
- **Next action:** see `TEST_COVERAGE_REPORT.md`.

### 3.11 Research — 3.0/5
- **Present:** protocol trade-off evaluation; energy math in hardware docs.
- **Missing:** datasets, baselines, statistical methodology — see `RESEARCH_VALIDATION_PLAN.md`.
- **Next action:** run the digital twin parameter sweeps as synthetic baselines now; publish after field data.

### 3.12 Deployment — 1.5/5
- **Present:** field protocols + log template; now `FIELD_TRIAL_EXECUTION_GUIDE.md` + `HARDWARE_INTEGRATION_GUIDE.md`.
- **Missing:** any field result; regulatory approvals (India 865–867 MHz, WPC); site logistics.
- **Next action:** lab demo (Milestone A) → 3-node outdoor demo → seasonal pilot.

---

## 4. Ranked gap list (by engineering impact)

| Rank | Gap | Impact | Current state | Effort | Depends on |
|---|---|---|---|---|---|
| 1 | **Hardware bring-up (G5)** — assemble 3 nodes + gateway, verify every driver on silicon | Critical: nothing is field-validated | No hardware ever assembled | 3–5 d | Parts |
| 2 | **ESP-IDF port + V1 binary protocol** (frames, hop ACK, replay window, MIC) | Critical: prototype JSON is lab-grade; pilot needs the binary protocol | Spec complete; Arduino prototype works | 2–4 wks | G5 for validation |
| 3 | **ADC calibration + battery-curve coefficients (G9)** | High: battery % is fiction until calibrated | Curve + filter exist | 1 d | G5 |
| 4 | **Sleep/active current measurement** | High: 200-day reserve rests on ≤30 µA sleep | Target set; nothing measured | 1 d | G5 |
| 5 | **Watchdog + RTC crash counters in firmware** | High for unattended | Partial (deep-sleep retry loop) | 1–2 d | — |
| 6 | **Wire.begin() explicit init + sensor fault latching** | Medium | Fault flags done; init pending | 0.5 d | G5 |
| 7 | **Solar harvest + duty-cycle model in the digital twin** | Medium: validates mAh/day before deployment | Energy model only | 1–2 d | — |
| 8 | ~~865–867 MHz band + matching antenna (G12)~~ | High for India pilot | **RESOLVED 2026-08-15**: firmware default now 865.5 MHz; V1 BOM antenna 865–868 MHz; V0 915 MHz BOM archived | ~0.5 d (done) | — |
| 9 | **Gateway firmware + backhaul (G13)** | High for pilot | None (serial only) | 5–7 d | G3 |
| 10 | **Regulatory approvals (G15)** | High for pilot | None | — | G12 |

---

## 5. Overall verdict

| Capability | Confidence | Basis |
|---|---|---|
| Lab demo (2–3 nodes, serial gateway) | **90–95%** | Everything buildable + tested; only hardware assembly and the echo-level/ADC checks remain |
| Engineering prototype (3 nodes, 2 wks, solar) | **60–70%** | Power architecture + sleep measurement are the remaining unknowns (G8/G9/G10 now designed, unmeasured) |
| Assam seasonal pilot | **30–40%** | Requires ESP-IDF binary protocol, gateway backhaul, regulatory approvals, and field characterization — all absent but now specified |

**Bottom line:** the repository now meets the "hardware integration is a validation task, not a design task" objective for the **V0 JSON prototype**. For the V1 buoy deployment, the design (architecture, protocol, power, OTA, FADCR, digital twin) is complete; the engineering execution remaining is the ESP-IDF port and the physical bring-up.
