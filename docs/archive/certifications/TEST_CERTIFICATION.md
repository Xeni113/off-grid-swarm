# TEST_CERTIFICATION — Phase 3 (Test Coverage Certification)

**Date:** 2026-08-17 · **Author:** Independent Certification Board
**Method:** enumerate what is tested and what is not, from the RUN_TEST list
(44 native), the sim suite (146), and the three parity gates — each re-run
this session. Dead code / untested paths / untested error and recovery paths
are listed explicitly. No coverage claim exceeds the executed evidence.

---

## 1. What IS tested (executed this session)

| Suite | Evidence |
|---|---|
| Native unit tests | **44/44 PASS** (`cd firmware && test\run_native_msvc.bat`) |
| Simulator suite | **146/146 PASS** (`python simulation/test_simulator.py`) |
| Link-adaptation parity | **PASS** (61 ops replayed; drift check byte-identical) |
| FADCR parity | **PASS** (152 ops replayed; drift check byte-identical) |
| Security parity | **PASS** (RFC-8439-verified reference; drift check byte-identical) |
| ESP32-S3 build | **SUCCESS, 0 warnings** (RAM 9.6 %, Flash 14.4 %) |

Covered areas (native): packet codec (telemetry + mesh + command + fault
flags + backward compat + malformed rejection), config defaults/setters/NVS
via mock, battery curve + energy classification + hysteresis + TX policy,
LoRa RX length guard, dedup + hop limit, NMEA parser, movement analyzer,
tamper + geofence, recovery beacon + battery recovery, G16/G17 driver math
(MS5837 CRC + datasheet vectors, BME280 datasheet vector + chip-id), FADCR
router (ETX, prediction, cache, selection, failover, expiry, bounds),
FADCR mesh integration, security (RFC vectors, 39 differential AEAD cases,
8 tamper cases, replay, integration, config, perf), link adaptation
(61-op parity replay, engine, LoRaManager integration, perf).

Covered areas (sim): FADCR decision math, ADV origination/propagation/dedup,
route learning, directed forwarding vs flood, failover, expiry, flood
fallback, sustained metrics, battery depletion, drift, node failure,
adaptive-link engine hysteresis + airtime model + twin campaigns.

## 2. What is NOT tested (with evidence)

| Path | Classification | Evidence / why |
|---|---|---|
| **Hardware-in-the-loop (any physical measurement)** | **[MISSING]** | Zero physical nodes exist; every electrical value in the repo is [ESTIMATED]/[UNKNOWN]; PB-1 open. Sleep ≤ 30 µA, TX/RX current, radio loopback, brownout, VEXT polarity, echo level-shift, I2C scan, 10 m probe cable, ADC calibration — all G5 bench items, none executed |
| **Watchdog behavior** | **[MISSING]** | Not implemented (grep-verified zero); nothing to test |
| **FreeRTOS / task-level behavior** | **[MISSING]** | Not implemented; superloop only |
| **`TelemetryManager` loop end-to-end** | **[MISSING]** | No injectable clock; alarm-latch transitions and deep-sleep scheduling not exercised deterministically (documented gap in `TEST_COVERAGE_REPORT.md` §3) |
| **Serial provisioning parser** | **[MISSING]** | `Serial.available()` absent in the mock; ESP32-only code path untested |
| **Retry journal / TX retry timing** | **[MISSING]** | Timing-based path not exercised (needs clock injection) |
| **OTA** | **[MISSING]** | Not implemented (deferred to ESP-IDF); strategy doc only |
| **CAD / CSMA collision avoidance** | **[MISSING]** | Not implemented (ALOHA random backoff); sim models collisions but not CAD |
| **Gateway IP/storage backhaul** | **[MISSING]** | Not implemented; gateway is a serial printer (documented P2, TC-2) |
| **Nonce wrap boundary (CC-1)** | **[MISSING]** | No test drives `seq` past 65,536; the wrap defect is untested and undetected |
| **Duty-cycle budget enforcement** | **[MISSING]** | Airtime is *accounted* in the sim; the radio-refusal rule is not modeled or implemented |

## 3. Dead code / orphan paths identified

- `MeshSecurityManager::openCommand`/`tryOpenCommand` — command envelopes
  exist and are tested, but commands are **consumed locally, never routed**;
  the radio command path (`tgt` addressing) has no end-to-end harness.
- `recovery_manager` beacon modes — compiled + unit-tested at the manager
  level; no radio-level integration test (physical beacon needs hardware).
- `LinkQuality::predictDegradationS` firmware port — unit/parity-tested, but
  nothing in the live firmware consumes the prediction (same as the sim's
  FADCR: prediction is informational).

## 4. Scorecard

| Area | Verdict | Note |
|---|---|---|
| Logic-level code coverage | **[VERIFIED]** | All shipped modules have tests; 44/44 + 146/146 + 3 parity gates green |
| Security correctness | **[PARTIAL]** | Vectors + parity + tamper/replay PASS; **CC-1 wrap defect untested** |
| Hardware/electrical | **[MISSING]** | Zero HIL evidence — this is the binding constraint |
| Runtime-integrity paths (watchdog, brownout, radio hang) | **[MISSING]** | No implementation, no tests |

**Verdict: the software stack is covered at the logic level; the certification
cannot certify runtime or electrical behavior, and the security layer's
nonce-uniqueness boundary is untested. Per the Phase-3 error-containment gate
these are recorded in `BLOCKING_ISSUES.md`.**
