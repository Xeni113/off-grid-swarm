# Test Coverage Report — Off-Grid Swarm

**Date:** 2026-08-15
**Scope:** Automated test inventory, requirement-to-test mapping, and coverage gaps for the V0 prototype + digital twin.

---

## 1. Test inventory

> **Updated 2026-08-16 (audit):** native suite is now **20 tests**, sim suite is **127 asserts**, ESP32 build RAM 7.5 % / Flash 13.6 %. Asset-protection rows added below. See `docs/TEST_COVERAGE_AUDIT.md` for the fresh audit.

### 1.1 Firmware native suite — `firmware/test/test_native.cpp` (20 tests, all PASS)

| Test | Covers | Result |
|---|---|---|
| `test_packet_manager_telemetry_serialization` | Telemetry JSON round-trip | ✅ |
| `test_packet_manager_mesh_serialization` | Mesh JSON round-trip | ✅ |
| `test_config_manager_defaults` | Default config + setters | ✅ |
| `test_power_manager_battery_percentage` | LiFePO4 curve bounds | ✅ |
| `test_packet_fault_flags_serialization` | fault/solar/charge fields + legacy backward compat | ✅ |
| `test_packet_mesh_validation_rejects_malformed` | hop budget, battery %, water bound, missing keys, valid frame with health fields | ✅ |
| `test_config_setters_and_validation` | Range validation (freq/interval/power/SF/node-id), persistence, alarm latch | ✅ |
| `test_power_energy_classification` | 4-level classification, hysteresis transitions, TX policy | ✅ |
| `test_lora_poll_receive_guard` | 512 B frame guard, valid RX + RSSI/SNR | ✅ |
| `test_lora_mesh_deduplication` | Dedup, cross-node uniqueness, hop limit | ✅ |
| `test_nmea_parser` | NMEA GGA/GLL/RMC, checksum, corrupt/void fix | ✅ |
| `test_movement_analyzer_states` | STILL/VIBRATING/MOVING/TRANSPORTED + thresholds | ✅ |
| `test_tamper_enclosure_and_mount` | Tamper latch, alert types, movement escalation | ✅ |
| `test_geofence_breach_and_hysteresis` | Breach/clear hysteresis + persisted restore | ✅ |
| `test_recovery_database_neighbors` | Neighbor/RSSI history + eviction | ✅ |
| `test_recovery_manager_beacon` | Beacon modes + power policy | ✅ |
| `test_battery_recovery_final_packet` | CRITICAL final packet + emergency save + hibernation gating | ✅ |
| `test_packet_asset_fields_and_command_codec` | fault/tamper/zone fields + RECOVER/BEACON/PING codec | ✅ |
| `test_config_asset_protection_keys` | AP config keys + persistence | ✅ |

**Runner (hosts without gcc/g++, e.g. Windows ARM64):** `firmware/test/run_native_msvc.bat` → MSVC build + Unity run.

### 1.2 Simulation suite — `simulation/test_simulator.py` (127 asserts, all PASS — count updated 2026-08-16; the 28-assert table below covers only the original FADCR/digital-twin groups, now extended with FADCR Phase 2/3 integration tests)

| Group | Asserts | Covers |
|---|---|---|
| FADCR link/ETX | 3 | EWMA link quality, saturation, degraded |
| FADCR degradation prediction | 3 | Declining/stable/degraded link prediction |
| FADCR routes | 4 | Selection, expiry, failover, flood fallback, refresh dedup |
| FADCR cost accumulation | 1 | Advertisement + local cost + hop penalty |
| Digital twin legacy demo | 3 | Flood alert delivery, hop budget, origin |
| Digital twin sustained | 5 | Metrics completeness, ratio bounds, avg hops, battery bounds, hop budget |
| Battery depletion | 2 | Death at 0 mAh, deliveries stop |
| Drift / flood current | 3 | Buoys move, anchors/gateways fixed |
| Node failure | 2 | Failure kills relay, gateway still receives |
| FADCR demo | 1 | Demo output |

### 1.3 Build gates

| Gate | Command | Status |
|---|---|---|
| ESP32-S3 target build | `cd firmware && python -m platformio run -e esp32s3-devkitc-1` | ✅ PASS (RAM 7.5%, Flash 13.6% — re-measured 2026-08-16) |
| Native (gcc hosts) | `cd firmware && pio test -e native` | ⚠ blocked here (no gcc); use MSVC runner |
| Digital twin smoke | `python simulation/mesh_simulator.py` | ✅ PASS |
| Sustained scenario | `python simulation/mesh_simulator.py --scenario sustained --cycles 288` | ✅ PASS |

---

## 2. Requirements → tests mapping

| Requirement (source) | Test(s) | Status |
|---|---|---|
| "No fabricated telemetry" (REPOSITORY_TRUTH fix) | `test_packet_fault_flags_serialization` (explicit fault bits), validation tests | ✅ |
| Sensor error ≠ no flood (G4) | fault flags + validation rejection tests | ✅ |
| Unique node ID (G2-partial) | `test_config_setters_and_validation` | ✅ |
| Build from repo (G1) | ESP32 build gate | ✅ |
| Energy classification + hysteresis (POWER_MANAGEMENT.md) | `test_power_energy_classification` | ✅ |
| Malformed frames dropped pre-routing (SECURITY) | `test_packet_mesh_validation_rejects_malformed` | ✅ |
| RX buffer safety (memory risk) | `test_lora_poll_receive_guard` | ✅ |
| Dedup + hop limit (architecture.md) | `test_lora_mesh_deduplication` | ✅ |
| FADCR: cost/score/degrade/cache/failover (Phase 4) | FADCR groups | ✅ |
| Twin: roles/loss/failure/battery/drift/current (Phase 5) | Digital-twin groups | ✅ |

---

## 3. Coverage gaps (honest)

| Gap | Why it exists | Resolution |
|---|---|---|
| Hardware-in-loop (HIL) | No physical node ever assembled | Milestone A bring-up (see `HARDWARE_INTEGRATION_GUIDE.md`): sleep current, DIO1 wake, radio reset recovery, brownout, Vext polarity |
| `TelemetryManager` state machine end-to-end | MSVC compile is possible; a full-loop test needs fake time control (the loop uses `millis()`) | Add a test hook for injectable clock; then test alarm latch transitions and deep-sleep scheduling deterministically |
| Serial provisioning parser | ESP32-only (`Serial.available()` absent in mock) | Add a mock `Serial` RX buffer + parse tests, or move parsing to a pure function |
| Retry journal | Timing-based path not exercised | Clock-injection hook (same as above) |
| OTA test matrix | No OTA implementation (deferred to ESP-IDF) | Build after ESP-IDF port; matrix is fully specified in `OTA_UPDATE_STRATEGY.md` §7 |
| Solar harvest / duty budget in twin | Model not yet added | Next simulation increment |

---

## 4. Coverage scorecard

| Area | Automated coverage | Notes |
|---|---|---|
| Packet codec | High | Both serializers, backward compat, bounds |
| Packet validation | High | All rejection classes tested |
| Config | Medium | Setters + defaults; NVS persistence only via mock |
| Power math | High | Classification + hysteresis + curve |
| Mesh dedup/hops | High | Behavior + guards |
| FADCR | High | All five required behaviors + assumptions |
| Digital twin | High | All Phase-5 requirements exercised |
| State machine | Low | Needs clock injection |
| Hardware | Zero (by definition) | HIL checklist in the integration guide |
| OTA | Zero | Deferred |

**Overall: the software stack is test-covered at the logic level; the binding constraint is now hardware bring-up, not code coverage.**
