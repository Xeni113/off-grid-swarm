# Firmware Test Results

**Date:** 2026-08-15
**Target:** `esp32s3-devkitc-1` (ESP32-S3, Arduino framework) + native host (MSVC) + digital twin

## Build gates

| Check | Command | Result |
|---|---|---|
| Production firmware compile/link | `cd firmware && python -m platformio run -e esp32s3-devkitc-1` | **PASS** (RAM ~6.5%, Flash ~11%) |
| Native unit tests | `cd firmware && test\run_native_msvc.bat` | **PASS — 20 Tests, 0 Failures** |
| Digital twin suite | `python simulation/test_simulator.py` | **PASS — 28 asserts, 0 failures** |
| Sustained scenario smoke | `python simulation/mesh_simulator.py --scenario sustained --cycles 10` | **PASS** |

## Native test suite (20)

Packet telemetry round-trip, mesh round-trip, config defaults, battery curve, fault-flag serialization + legacy backward-compat, malformed-frame rejection (hop budget / battery / water bound / missing key), config setter validation + alarm latch, energy classification + hysteresis + TX policy, LoRa RX length guard + RSSI/SNR, mesh dedup + hop limit, NMEA parser (GGA/GLL/RMC + checksum + corrupt/void fix), geofence breach/clear hysteresis + persisted restore, tamper latch + alert types + movement escalation, movement analyzer state machine + thresholds, recovery beacon mode switching + power policy, battery critical save-state + hibernation gating, neighbor/RSSI history + eviction, command codec (beacon on/off, force TX, ping).

## Simulation suite (28)

FADCR: ETX learning/saturation, degradation prediction (declining/stable/degraded), route selection/expiry/failover/flood-fallback/refresh, cost accumulation, demo. Digital twin: legacy flood delivery, sustained metrics, battery depletion, buoy drift vs anchor fixity, node failure.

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
| Geofence breach detection with hysteresis + persisted restore | PASS (code + unit tests) |
| IMU movement state machine (STILL/VIBRATING/MOVING/TRANSPORTED) + thresholds | PASS (code + unit tests) |
| Recovery beacon: LED/buzzer duty-cycle modes + remote `BEACON ON/OFF` command | PASS (code + unit tests) |
| Battery-critical: final packet, emergency save state, hibernation, beacon on power | PASS (code + unit tests) |
| NMEA GPS parser (GGA/GLL/RMC, checksum, invalid fix handling) | PASS (code + unit tests) |

## Hardware-in-loop procedure required for final field sign-off

1. Flash `firmware.bin`; confirm `N` + 12-hex node ID persists across reset.
2. Disconnect JSN-SR04T or MPU6050 → payload carries the fault bit (0x01 / 0x02), never "dry".
3. Reconnect sensors; verify a real sample produces an SX1262 TX; second node/gateway confirms RX payload, RSSI, SNR, forwarding.
4. Measure sleep current (target ≤ 30 µA); confirm VEXT off in sleep and the rail toggles per polarity HIGH=ON.
5. Stage battery to 3.0 V / 2.9 V and verify CRITICAL / BROWNOUT_GUARD behavior with no reset loop.
6. Inject a TX failure (remove antenna) and confirm in-window retry + survival.

Hardware radio, sleep-current, and brownout behavior cannot be truthfully claimed as physically verified in this environment because no ESP32-S3/SX1262 board is attached.
