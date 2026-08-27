# Deployment Roadmap — Off-Grid Swarm Mesh

**Date:** 2026-08-13
**Ground truth sources:** `docs/REPOSITORY_TRUTH_REPORT.md`, `docs/HARDWARE_SOFTWARE_GAP_ANALYSIS.md`, `docs/TARGET_ARCHITECTURE_AUDIT.md` (all read-only audits, verified by live builds).
**Tags:** [VERIFIED] = confirmed from repository content or live build/run · [INFERRED] = derived logically · [PROPOSED] = a plan choice, not in the repo · [UNKNOWN] = not determinable from the repository.
**Constraint honored:** no capability is assumed to exist unless verified; no new features are invented — every roadmap item uses functionality already present in the repository, or is explicitly labeled as requiring new code.

---

## 1. Current maturity level

| Domain | Level | Evidence |
|---|---|---|
| **Simulation** | **Working** — models the mesh concept | `simulation/mesh_simulator.py` executes end-to-end (15 nodes + gateway, backoff, loss, hop limits). Does **not** model firmware specifics (32-slot dedup cache, shared default node ID). [VERIFIED] |
| **Firmware** | **Tested logic, unbuildable target as-shipped** | Native suite: 5/5 PASS (MSVC build; one mock fix needed). ESP32 target: fails on 2 one-line errors; builds cleanly with both fixed (RAM 6.5%, Flash 11.0%). [VERIFIED] |
| **Hardware** | **Documentation only** | Wiring reference + block diagram + BOM (~$33.75/node); no schematics/PCB; no assembly or power measurements; roadmap Phase 1/2 unchecked. No evidence any node was ever built. [VERIFIED / UNKNOWN on actual boards] |
| **Networking** | **Simulation-level** | Mesh logic (flood, dedup, hop limit 5) real and unit-tested; ALOHA backoff mislabeled as CSMA; no RF has ever been transmitted. [VERIFIED] |
| **Power** | **Code-level only, non-functional end-to-end** | ADC + battery curve implemented; deep sleep, solar, charge logic are dead code; Vext polarity inverted vs hardware doc; documented 3.2 V cell → DevKitC-1 LDO path likely can't regulate. [VERIFIED / INFERRED] |
| **Gateway** | **Absent in firmware** | No gateway role/build; only the simulator models a sink; serial JSON line is the sole egress. [VERIFIED] |
| **Deployment** | **Nothing** | `field-tests/` = protocols + blank template; zero results. [VERIFIED] |

**Net maturity:** *functional simulation + host-tested firmware logic + hardware documentation.* Every subsequent milestone starts from this exact point.

---

## 2. Gap-to-deployment matrix

Effort is [PROPOSED] engineering-days for a single engineer familiar with the codebase. Dependencies refer to other rows.

| # | Missing capability | Why required | Current status | Blocking severity | Effort | Depends on |
|---|---|---|---|---|---|---|
| G1 | ESP32 build fixes (2 one-line changes) | Without them no binary exists for any test | Errors at `lora_manager.cpp:140`, `config_manager.cpp:30` [VERIFIED]; fix verified to build | **CRITICAL** | 0.5 d | — |
| G2 | Per-node provisioning (serial parser → `setNodeId`/`setSimulatedMode`/`updateConfig`) | All nodes share ID "BB01" and default to simulated sensors; multi-node networking and real data are impossible without it | Setters exist but have zero call sites [VERIFIED] | **CRITICAL** | 2–3 d | G1 |
| G3 | Gateway receive role (pollReceive → print, no forward) | A sink is required to prove delivery in any test | `pollReceive`/`deserializeMesh` exist and are reusable [VERIFIED]; no role code | **CRITICAL** (for demo) | 2 d | G1, G2 |
| G4 | Sensor-error propagation (use `readSensors()` return; flag failures in payload) | A dead ultrasonic must not read as "no flood" | Return discarded at `telemetry_manager.cpp:91`; failure → water=0 [VERIFIED] | **HIGH** | 1–2 d | G1 |
| G5 | Hardware bring-up: 3 nodes + 1 gateway on breadboard | Every driver is untested against real silicon | No assembly evidence; roadmap Phase 1 unchecked [VERIFIED] | **CRITICAL** | 3–5 d | boards/parts [UNKNOWN availability] |
| G6 | Vext polarity resolution + rail verify | Firmware drives HIGH=ON; hardware doc says LOW=ON — one of them powers the rail off | Contradiction documented in `HARDWARE_SOFTWARE_GAP_ANALYSIS.md` §5 [VERIFIED] | **CRITICAL** (with hardware) | 0.5–1 d | G5 |
| G7 | Watchdog + reboot-on-init-failure | `while(true)` brick on boot failure (`main.cpp:28-30`); fatal for unattended use | Absent [VERIFIED] | **HIGH** (unattended) / **MEDIUM** (demo) | 1 d | G1 |
| G8 | Power architecture decision (regulator/boost, charger wiring, sleep strategy) | Documented 3.2 V → LDO path likely can't regulate; sleep target < 20 µA unreachable with SX1262 on always-on rail | No design exists; `enterDeepSleep` dead [VERIFIED / INFERRED] | **HIGH** (for B/C) | 2–3 d design | G5 |
| G9 | Low-voltage cutoff + ADC calibration | Without it the cell deep-discharges and battery % is fiction | Curve exists (`power_manager.cpp:58-71`); no action on it; single uncalibrated constant [VERIFIED] | **HIGH** (for B/C) | 1–2 d | G5 |
| G10 | Deep sleep integration | Required for multi-week/multi-month runs | `enterDeepSleep` fully implemented, zero call sites [VERIFIED] | **MEDIUM** (demo) / **HIGH** (pilot) | 2–3 d | G8, G9 |
| G11 | Collision handling (real CSMA/listen-before-talk or accepted ALOHA limits) | 3-node demo tolerates ALOHA; 100-node pilot will not | Backoff is random delay labeled CSMA [VERIFIED] | **MEDIUM** (demo) / **HIGH** (pilot) | 2–4 d (if CSMA) | G1 |
| G12 | Radio band decision (915 vs 865–867 MHz for India) + matching antenna | Legal operation + link margin in vegetation | 915 MHz default; 915 MHz antenna in BOM [VERIFIED]; India allocation is 865–867 [INFERRED] | **HIGH** (for pilot) / none (demo in-lab) | ✅ **RESOLVED 2026-08-15**: firmware default 865.5 MHz, V1 BOM antenna 865–868 MHz (`config_manager.cpp`, `ENGINEERING_MATURITY_REPORT.md`; audit 2026-08-16) | G5 |
| G13 | Gateway backhaul (WiFi/LTE) + data logging | Pilot needs off-site visibility; serial-only egress is insufficient | Nothing exists (no WiFi/MQTT/HTTP/SD) [VERIFIED] | **HIGH** (pilot) / **not needed** (demo) | 5–7 d | G3, G8 |
| G14 | Field range/vegetation characterization | RSSI/SNR vs distance under monsoon conditions is the core design unknown | No field data [VERIFIED] | **HIGH** (for C) | 2–4 d field | G5, G11 |
| G15 | Regulatory/comms approvals for pilot spectrum and site access | Deployment requirement, not technical | No evidence in repo [UNKNOWN] | **HIGH** (pilot) | — | G12 |

---

## 3. Milestone roadmap

### Milestone A — Lab Prototype
*Goal: two nodes exchange real sensor telemetry over RF in a lab, delivered to a serial gateway.*

- **Hardware:** 2× breadboard sensor nodes (ESP32-S3 + SX1262 + JSN-SR04T + MPU6050 + battery), 1× gateway node; bench power supply. [PROPOSED — parts UNKNOWN availability]
- **Firmware:** G1, G2, G3, G4, G6, G7. Real sensors forced via provisioning (existing `setSimulatedMode`); serial provisioning parser (new, ~200 lines).
- **Network functionality:** flood mesh with dedup + hop limit 5 (already implemented); gateway receives and prints — no forwarding.
- **Test criteria:** `pio run -e esp32s3-devkitc-1` green from the repo (after G1); native suite green unmodified; both nodes read real water/tilt; gateway prints both nodes' telemetry with RSSI; Vext rail toggles correctly.
- **Exit criteria:** sustained 2-node + gateway exchange for ≥ 24 h with real sensors; all 5 native tests + build green.

### Milestone B — Engineering Prototype
*Goal: 3 nodes survive a 1–2 week unattended run on battery + solar.*

- **Hardware:** add solar panel + CN3152 charger board + battery to each node (BOM items exist); resolve the power architecture (G8) — regulator/boost decision [PROPOSED design, not in repo].
- **Firmware:** G9 (cutoff + calibrated ADC), G10 (deep sleep wired into the state machine using existing `enterDeepSleep`), G7 hardened, G11 (listen-before-talk or quantified ALOHA budget).
- **Network functionality:** as A, plus measured duty cycle and collision accounting; optionally 865–867 MHz if testing outdoors in India (G12).
- **Test criteria:** sleep current measured (target < 20 µA [PROPOSED]); 2-week soak with solar charging; battery % tracks a calibrated multimeter within ±5 points; no reboots during soak; packets received at gateway > 90% of transmitted (per-node).
- **Exit criteria:** 3 nodes run 14 days unattended; energy balance positive; watchdog-recovery demonstrated once intentionally.

### Milestone C — Field Prototype
*Goal: the 3-node outdoor flood monitoring demonstration (critical path target).*

- **Hardware:** weatherproofing — IP68 junction box + cable glands (BOM items); pole/attachment; gateway on high ground. [PROPOSED]
- **Firmware:** as B, minimal changes (log-only gateway, alarm validation).
- **Network functionality:** real range + vegetation characterization (G14); alarm path proven by staged water rise.
- **Test criteria:** 3 nodes along a stream/channel, 200–800 m spacing [PROPOSED]; alarm triggers within 30 s of threshold breach at gateway; telemetry survives a rain event; gateway serial log complete.
- **Exit criteria:** 3-node demo sustained ≥ 3 days; ≥ 1 staged or natural flood event correctly alarmed; data recovered.

### Milestone D — Pilot Deployment
*Goal: 5-node (per `docs/roadmap.md` Phase 3) village deployment with off-site visibility.*

- **Hardware:** production-grade nodes (roadmap Phase 2 PCB [PROPOSED]); gateway with backhaul.
- **Firmware:** G13 (backhaul + gateway data logging); alerting on threshold breach.
- **Network functionality:** multi-hop delivery to gateway over the season; documented loss rates.
- **Test criteria:** one full monsoon season [PROPOSED]; ≥ 95% uptime per node; alarms reach the monitoring team; battery never below cutoff.
- **Exit criteria:** sustained pilot with ops runbook; regulator approvals obtained (G15); decision data for production.

---

## 4. Critical path — "3-node outdoor flood monitoring demonstration"

The minimal task chain (all effort in engineer-days, serial except where parallelizable):

```
G1  Fix ESP32 build (2 lines) + mock fix, verify build + tests       0.5 d
 │
G2  Serial provisioning (nodeId, real-sensor mode, freq/interval)     2–3 d
 │
G3  Gateway receive role (pollReceive → print, no forward)            2 d
 │
G5  Assemble 3 sensor nodes + 1 gateway; verify each peripheral       3–5 d   (hardware lead time UNKNOWN — order early)
 │
G6  Resolve Vext polarity; verify rail on/off                         0.5 d
 │
G4  Sensor-error flags (must-have before field)                       1 d
 │
G7  Watchdog + reboot-on-init-failure (cheap insurance for field)     1 d
 │
    Lab RF test: 3 nodes + gateway mesh, real sensors, 24 h           1–2 d
 │
    Field test: 3 nodes along a stream, gateway on high ground        2 d
 │
    == 3-NODE OUTDOOR DEMO ==
```

**Total: ≈ 13–17 engineer-days** plus parts procurement (UNKNOWN). **Deliberately excluded from the critical path** (not needed for the demo): deep sleep, solar/charger integration, WiFi backhaul, CSMA, 865 MHz band change, PCB, enclosure design. The demo can run on fresh batteries or USB for 1–3 days; the gateway is tethered to a laptop over serial (the only egress that exists).

**Critical risk on the path:** G5 (hardware) — nothing has ever been assembled; every driver meets silicon for the first time here. Everything else is small, verified, or both.

---

## 5. Architecture freeze recommendation

**Freeze now** (stable, verified, low risk of change):
- HAL pin map — all 13 pins, matched to `hardware/archive/README_V0.md` §2 (`hal_interface.h:14-27`). [VERIFIED consistent]
- JSON packet schema — `node, water, battery, temp, tilt, timestamp` (+ `seq, hops` for mesh) (`packet_manager.cpp`). Backward-compat burden on the wire; tests pass.
- Manager decomposition — Config/Power/Sensor/Packet/LoRa/Telemetry split; native-host testability pattern.
- Mesh parameters — hop limit 5; 5 min / 30 s interval defaults; 200 mm alarm threshold.
- NVS key layout — `offgrid_swarm` namespace, 11 keys.

**Still experimental — do not freeze:**
- Collision avoidance (ALOHA backoff vs real CSMA) — G11.
- Dedup cache sizing (32 slots) — G2/G11 will change traffic assumptions.
- Power architecture (regulator/boost/charger/sleep topology) — G8; nothing is built yet.
- Sleep strategy (timer vs event wake, intervals) — G10.
- Battery curve coefficients — uncalibrated; freeze only after G9.
- Radio band (915 vs 865–867 MHz) — G12; regulatory-driven.
- Gateway role details (sink behavior, logging format) — G3.

**Remove:**
- `LoRaManager::injectTestPacket()` (`lora_manager.cpp:139-141`) — a build breaker with no call sites; if a test hook is ever wanted, gate it `#ifdef TARGET_NATIVE`. [VERIFIED dead + harmful]
- `PacketManager::deserializeTelemetry()` (`packet_manager.cpp:30-54`) — no production call sites; RX path uses `deserializeMesh`. [VERIFIED dead]
- The "Blink LED or halt" comment/logic in `main.cpp:29` — no LED pin exists; replace with the G7 watchdog behavior. [VERIFIED fictional]
- The inverted-polarity gate description in `hardware/archive/README_V0.md` §3 — must be corrected (not merely removed) to match the firmware polarity chosen in G6.

---

## 6. Final verdict

| Outcome | Confidence | Justification |
|---|---|---|
| **A. Research demo** (2–3 nodes, lab/bench, short runs) | **90–95%** | Everything needed is either in the repo (all five sensor drivers + FADCR routing + mesh logic + tests green: native 34/34, sim 127/127, ESP32 build PASS) or a 2-line fix (build); the only external dependency is boards and a serial laptop gateway. Confidence capped by UNKNOWN parts availability and the unassembled hardware. |
| **B. Engineering prototype** (3 nodes, weeks unattended, solar+battery) | **55–65%** | Requires resolving the power architecture (G8 — currently likely non-functional [INFERRED]), deep-sleep integration, calibration, and real soak time. All code paths exist or are small, but the power/hardware unknowns are the kind that consume months, not days. |
| **C. Assam pilot deployment** (5-node seasonal deployment) | **25–35%** | Adds regulatory/band decisions, backhaul, data logging, ops, and site logistics — all entirely absent [VERIFIED] — plus everything in B. Confidence reflects the large non-technical surface (approvals, procurement, weather exposure) that this repository cannot influence. |

**Bottom line:** the repository is a credible foundation for a **research demo today** (13–17 engineer-days to the 3-node outdoor demonstration, per §4), a plausible **engineering prototype within one development cycle**, and a **plausible pilot only if the power architecture and gateway/backhaul gaps are closed and field verification succeeds** — the roadmap's own Phase 0→3 structure says the same.
