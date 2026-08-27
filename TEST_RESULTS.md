# Firmware Test Results

**Date:** 2026-08-15 (updated 2026-08-17)
**Target:** `esp32s3-devkitc-1` (ESP32-S3, Arduino framework) + native host (MSVC) + digital twin

## Build gates

| Check | Command | Result |
|---|---|---|
| Production firmware compile/link | `cd firmware && python -m platformio run -e esp32s3-devkitc-1` | **PASS** (RAM 9.6%, Flash 14.4% — re-measured 2026-08-17; +6.3 kB RAM/+5.8 kB flash from the FADCR router port, +≈0.5 kB RAM/+≈14 kB flash from the mesh security layer, +32 B RAM/+≈1 kB flash from the adaptive-link engine; 0 warnings) |
| Native unit tests | `cd firmware && test\run_native_msvc.bat` | **PASS — 44 Tests, 0 Failures** (20 → 27 G16/G17 → 34 FADCR port → 40 mesh security → 44 adaptive link, re-run 2026-08-17) |
| Digital twin suite | `python simulation/test_simulator.py` | **PASS — 146 asserts, 0 failures** (re-run 2026-08-17) |
| Sustained scenario smoke | `python simulation/mesh_simulator.py --scenario sustained --cycles 10` | **PASS** |

## Native test suite (40)

Packet telemetry round-trip, mesh round-trip, config defaults, battery curve, fault-flag serialization + legacy backward-compat, malformed-frame rejection (hop budget / battery / water bound / missing key), config setter validation + alarm latch, energy classification + hysteresis + TX policy, LoRa RX length guard + RSSI/SNR, mesh dedup + hop limit, NMEA parser (GGA/GLL/RMC + checksum + corrupt/void fix), geofence breach/clear hysteresis + persisted restore, tamper latch + alert types + movement escalation, movement analyzer state machine + thresholds, recovery beacon mode switching + power policy, battery critical save-state + hibernation gating, neighbor/RSSI history + eviction, command codec (beacon on/off, force TX, ping), G16/G17 driver vectors (MS5837 CRC/math, BME280 datasheet vector, stage math), **FADCR (port of `simulation/fadcr.py`)**: link ETX + degradation prediction, route cache/selection/expiry/failover, ADV cost accumulation, bounded-table eviction, **simulator parity replay (152 ops)**, mesh routing integration (ADV learning, directed forwarding, flood fallback, sink semantics, legacy-path regression), router performance measurement (59.8 ns/op selectRoute, router sizeof 6,272 B).

**FADCR parity gate:** `python tests/fadcr_parity/run_parity.py` → PASS (simulator drift check + firmware replay).

**Mesh security (RFC 8439 ChaCha20-Poly1305, added 2026-08-17):** RFC vectors (block/cipher/Poly1305/keygen/AEAD), 39 differential AEAD cases vs the Python reference, tamper rejection (8 cases, no fail-open), replay window + failover-retry exemption, per-origin counters, mesh integration (encrypted TX/RX, plaintext rejected when enabled), config/provisioning, perf (≈11.9 µs/op encrypt+decrypt 200 B, manager sizeof 416 B).

**Security parity gate:** `python tests/security_parity/run_parity.py` → PASS (fixture drift check + firmware replay). See `docs/MESH_SECURITY_REPORT.md` (incl. the AES-CMAC/AES-CTR → ChaCha20-Poly1305 spec change record).

**Adaptive link (added 2026-08-17):** engine hysteresis (SAVE/MID/BOOST via RSSI/SNR/ETX/retries, min-hold, consecutive, flip-flop, first-change exemption, non-canonical start), airtime model (SF monotonicity, payload monotonicity, CRC symbol cost), LoRaManager integration (ETX feed, TX-power apply, SF gating behind `adaptiveSf`, broadcast no-op), perf (4.2 ns/op evaluate, engine sizeof 24 B).

**Link-adaptation parity gate:** `python tests/link_adaptation_parity/run_parity.py` → PASS (13 scenarios, 61 ops: sim-computed decisions reproduced by firmware). See `docs/LINK_ADAPTATION_REPORT.md` (incl. the single-SF RX constraint and the honest airtime cost boundary on the default topology).

## Simulation suite (146)

FADCR: ETX learning/saturation, degradation prediction (declining/stable/degraded), route selection/expiry/failover/flood-fallback/refresh, cost accumulation, demo. Digital twin: legacy flood delivery, sustained metrics, battery depletion, buoy drift vs anchor fixity, node failure. Adaptive link: engine decisions + hysteresis, airtime model, healthy-chain twin campaign (airtime ▼ 59 %, delivery identical), default-topology honest boundary (BOOST cost without modeled RF benefit).

## Feature verification (code-reviewed + compiled; hardware validation pending)

| Feature | Status |
|---|---|
| No simulated sensor defaults; `SENSOR_ERROR` explicit | PASS (code + build) |
| Fault flags in telemetry (`fault` bitmask, `solar` mV, `charge`) | PASS (code + unit tests) |
| Malformed/out-of-range frames rejected pre-routing | PASS (code + unit tests) |
| Unique node ID from eFuse MAC, persisted | PASS (code + build) |
| Energy classification HEALTHY/CONSERVE/CRITICAL/BROWNOUT_GUARD + hysteresis | PASS (code + unit tests) |
| Deep-sleep scheduling (post-TX RX window → sleep) | Compiled; physical verification pending |
| Alarm latch across reset | Compiled; unit-tested via mock NVS |
| Serial provisioning (NODE/FREQ/TX/ALARM/THRESH/PWR/SF/SIM/SAVE/STATUS/RESET) | Compiled; bench verification pending |
| Init failure recovery (deep-sleep retry, sensing-only on radio failure) | Compiled; physical verification pending |
| LoRa RX 512 B length guard, heap-free RX path | PASS (code + unit tests) |
| Vext polarity HIGH=ON (G6) documented everywhere | PASS (docs corrected) |
| FADCR routing engine (cost/score/degrade/cache/failover) | PASS (28 simulation asserts) |
| Asset-protection modules (tamper / geofence / movement / recovery beacon / node-recovery DB / battery recovery) | PASS (code + unit tests + ESP32 build) |
| Tamper alert generation through mesh (fault flags + forced TX) | PASS (code + build) |
| Mesh security layer: RFC 8439 ChaCha20-Poly1305 AEAD, AAD over routing metadata, per-origin replay window, command envelope, key provisioning | PASS (code + unit tests + ESP32 build; RFC vectors + 39 differential cases + parity gate) |
| Geofence breach detection with hysteresis + persisted restore | PASS (code + unit tests) |
| IMU movement state machine (STILL/VIBRATING/MOVING/TRANSPORTED) + thresholds | PASS (code + unit tests) |
| Recovery beacon: LED/buzzer duty-cycle modes + remote `BEACON ON/OFF` command | PASS (code + unit tests) |
| Battery-critical: final packet, emergency save state, hibernation, beacon on power | PASS (code + unit tests) |
| NMEA GPS parser (GGA/GLL/RMC, checksum, invalid fix handling) | PASS (code + unit tests) |
| MS5837 probe driver (G16): PROM CRC-4 + 30BA model gates, D1/D2 @ OSR8192, second-order math vs datasheet vector | PASS (code + unit tests, 2026-08-17) |
| BME280 driver (G17): chip-id gate, cal decode (nibble-packed dig_H4/H5), forced mode, int32/int64 compensation vs Bosch example (25.08 C / 100653.25 Pa) | PASS (code + unit tests, 2026-08-17) |
| Stage/baro/RH telemetry fields + plausibility bounds; SensorManager stage math | PASS (code + unit tests, 2026-08-17) |

## Hardware-in-loop procedure required for final field sign-off

1. Flash `firmware.bin`; confirm `N` + 12-hex node ID persists across reset.
2. Disconnect JSN-SR04T or MPU6050 → payload carries the fault bit (0x01 / 0x02), never "dry".
3. Reconnect sensors; verify a real sample produces an SX1262 TX; second node/gateway confirms RX payload, RSSI, SNR, forwarding.
4. Measure sleep current (target ≤ 30 µA); confirm VEXT off in sleep and the rail toggles per polarity HIGH=ON.
5. Stage battery to 3.0 V / 2.9 V and verify CRITICAL / BROWNOUT_GUARD behavior with no reset loop.
6. Inject a TX failure (remove antenna) and confirm in-window retry + survival.

Hardware radio, sleep-current, and brownout behavior cannot be truthfully claimed as physically verified in this environment because no ESP32-S3/SX1262 board is attached.
