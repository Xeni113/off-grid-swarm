# TELEMETRY_PIPELINE_AUDIT — Phase C

**Date:** 2026-08-17 · **Author:** Independent Technical Auditor
**Scope:** the V1 data path `Sensor → Telemetry Manager → Packet Manager → Routing Layer → Radio Layer → Gateway`, in the **shipped Arduino firmware** (`firmware/src/`), cross-checked against `docs/MESH_PROTOCOL.md` (target design) and the simulation twin.
**Legend:** `[IMPLEMENTED]` `[TESTED]` `[PARTIALLY IMPLEMENTED]` `[MISSING]` `[DOCUMENTED]`

---

## 1. Stage-by-stage status

| # | Stage | Component (file) | Implemented | Tested | Documented | Evidence |
|---|---|---|---|---|---|---|
| 1 | Sensor acquisition | `sensor_manager.cpp` — JSN-SR04T (10 µs trig/echo, 30 ms timeout) + MPU6050 (I2C 0x68, tilt/motion-G) | ✅ | ✅ | ✅ | `[IMPLEMENTED][TESTED]`; fault bits `FAULT_SENSOR`/`FAULT_IMU`; native tests |
| 1b | **MS5837 probe (stage)** | `drivers/ms5837.{h,cpp}` | ✅ **IMPLEMENTED** | ✅ (7 new tests) | ✅ | G16 closed 2026-08-17 — `FAULT_PROBE` on failure |
| 1c | **BME280 (baro/RH)** | `drivers/bme280.{h,cpp}` | ✅ **IMPLEMENTED** | ✅ (7 new tests) | ✅ | G17 closed 2026-08-17 — `FAULT_BARO` on failure |
| 2 | Telemetry manager | `telemetry_manager.cpp` — `collectAndSend` (sensor read → alarm eval → serialize → TX), fault flags, energy gating, alarm latch | ✅ | ✅ | ✅ | `[IMPLEMENTED][TESTED]`; `selectIntervalMs` (5 min / 30 s alarm / 15 min CONSERVE / 1 h CRITICAL) |
| 3 | Packet manager | `packet_manager.cpp` — `serializeMesh`/`deserializeMesh` (JSON, `seq`+`hops`), validation + hop-budget check | ✅ | ✅ | ✅ | `[IMPLEMENTED][TESTED]` (`test_packet_manager_*`, validation rejects malformed) |
| 4 | Routing layer | `lora_manager.cpp` `processMeshRouting` — dedup (32-slot seen cache), hop budget `MESH_MAX_HOPS=5`, hop increment, serialize-forward; **FADCR** route-aware forwarding, ROUTE_ADV learning/rebroadcast, failover + flood fallback (`fadcr_router.h`, ported 2026-08-17); backoff in `telemetry_manager.cpp:207-231` | ✅ (FADCR + flood fallback) | ✅ (dedup + parity replay) | ✅ | `[IMPLEMENTED][TESTED]` — simulator parity via `tests/fadcr_parity/` (152-op replay); no per-hop ACK (documented knowledge-horizon divergence, `FADCR_TRACEABILITY.md` §6) |
| 5 | Radio layer | `lora_manager.cpp` — RadioLib `SX1262`: `begin`, `transmitRaw` (TX), `pollReceive` (RX + RSSI/SNR), `sleep()` (pre-deep-sleep, fix G10) | ✅ | ✅ (mocks) | ✅ | `[IMPLEMENTED][BUILDS]` — **no HIL evidence**; mock `RadioLib.h`; tests `test_lora_poll_receive_guard`, `test_lora_mesh_deduplication` |
| 6 | Gateway | same firmware, RX-only role — `handleIncomingPackets` prints RX payload to serial + forwards; **no dedicated gateway build/env** in `platformio.ini`; simulator has a sink | ⚠️ | ⚠️ | ⚠️ | `[PARTIALLY IMPLEMENTED]` — serial JSON is the sole egress; no IP/storage/DB bridge |

---

## 2. Sequence diagram — normal 5-minute cycle (leaf node)

```
RTC timer wakes node (fresh boot after esp_deep_sleep_start)
   │
   ▼
TelemetryManager::update()
   │  selectIntervalMs() → 300000 ms (tx) / 30000 (alarm) / 900000 (CONSERVE) / 3600000 (CRITICAL)
   ▼
PowerManager::setPeripheralPower(true)          ──► VEXT rail ON (DMG2305 gate)
   │
   ▼
SensorManager::readSensors()
   │  ├─ JSN-SR04T: 10 µs trig → pulseIn(echo, 30 ms timeout)
   │  ├─ MPU6050:   getEvent → tilt, motion-G
   │  ├─ MS5837 probe: D1/D2 @ OSR8192 → pressure → stage math (G16)
   │  └─ BME280: forced-mode → baro/rh/air temp (G17)
   │  faults: FAULT_SENSOR / FAULT_IMU set on failure — never fabricated data
   ▼
Alarm eval: water ≥ threshold OR tilt ≥ 30° OR tamper/geofence → latch + alarm interval
   │
   ▼
PacketManager::serializeMesh(packet)            ──► JSON {node, seq, hops, water, tilt,
   │                                                   battery, solar, charge, fault, ...}
   ▼
LoRaManager::transmitRaw(payload)               ──► SX1262 TX @ 865.5 MHz, +22 dBm
   │
   ▼
handleIncomingPackets()  (RX window, bounded)
   │  pollReceive → RSSI/SNR
   │  command frames consumed locally (never routed)
   │  processMeshRouting: dedup(32) → hops ≥ MESH_MAX_HOPS? discard → hops++ → serialize
   │  CONSERVE? only alarm frames forwarded
   │  backoff 100–500 ms → transmitRaw(forward)
   ▼
PowerManager::setPeripheralPower(false)         ──► VEXT OFF
LoRaManager::sleep()                            ──► SX1262 SLEEP (G10 fix)
TelemetryManager::enterDeepSleep(sleepMs)       ──► esp_deep_sleep_start()
```

## 3. Data-flow diagram

```
[ JSN-SR04T ]─┐
[ MPU6050   ]─┤→ SensorManager ──TelemetryData──► TelemetryManager
[ MS5837 ]───┘   (G16 IMPLEMENTED)                    │  alarm eval, energy policy
[ BME280 ]───┘   (G17 IMPLEMENTED)                    ▼
                                          PacketManager::serializeMesh (JSON mesh frame)
                                                          │
                                                          ▼
                                    ┌──────────── Routing (processMeshRouting) ────────────┐
                                    │  dedup │ hop budget (5) │ backoff │ energy gating    │
                                    └──────────────────────┬───────────────────────────────┘
                                                           ▼
                                              LoRaManager::transmitRaw / pollReceive
                                                           │
                                                           ▼
                                            SX1262 RF ──► neighbor nodes ──► ... ──► gateway
                                                                                       │
                                                      gateway handleIncomingPackets ──► serial JSON
                                                      (no IP/storage bridge — sole egress)
```

## 4. Failure points and their handling

| # | Failure point | Behavior today | Class |
|---|---|---|---|
| F1 | Ultrasonic timeout / IMU unreadable | `FAULT_SENSOR`/`FAULT_IMU` bit in payload; never "dry"; alarm still evaluated on other inputs | **HANDLED** `[TESTED]` |
| F2 | MS5837 / BME280 absent | **no stage data** — correct behavior, fault-flagged (`FAULT_PROBE`/`FAULT_BARO`), never fabricated | **HANDLED** (G16/G17 landed 2026-08-17; stage/baro/rh fields flow) |
| F3 | Radio init failure | sensing-only mode (`FAULT_RADIO`), not a brick (`HARDWARE_INTEGRATION_GUIDE.md` §1.1) | **HANDLED** `[DOCUMENTED]` |
| F4 | Duplicate storm / rebroadcast loop | 32-slot seen cache + hop budget 5 + random backoff | **HANDLED** `[TESTED]` — cache is small for dense fleets (doc'd limitation) |
| F5 | Collision (simultaneous TX) | ALOHA-style `delay(100 + millis()%400)`; **no CAD/listen-before-talk**; simulated collisions ~52/10 cycles (pre-FADCR) | **PARTIALLY HANDLED** — `MESH_READINESS_REPORT.md` calls for CAD + exponential backoff; FADCR only in simulation |
| F6 | Lost frame mid-mesh | **no hop-level ACK/retransmit** in firmware (spec'd in `MESH_PROTOCOL.md`/`FINAL_READINESS_REPORT.md`) | **OPEN — P2** |
| F7 | Energy drops to CONSERVE/CRITICAL | normal forwarding dropped, 15 min / 1 h cadence, hibernation path (asset-protection) | **HANDLED** `[IMPLEMENTED]` |
| F8 | RX window polling | bounded RX poll before deep sleep (radio sleeps after) — no missed-wake class | **HANDLED** (post-G10) |
| F9 | Gateway loss | leaf TX is one-way; no store-and-forward — frames lost if no RX window | **OPEN — P2** (no ACK/retransmit) |
| F10 | RSSI/SNR accuracy | values are real only on physical hardware — **zero HIL runs** | **OPEN — P1-3** |

## 5. Chain-level verdict

The **software chain is complete and green for the full frozen sensor set** (JSN-SR04T + MPU6050 + **MS5837 + BME280**): native suite **27/27** and ESP32 build PASS re-verified 2026-08-17 (G16/G17 landed; see `docs/SENSOR_IMPLEMENTATION_REPORT.md`). Two gaps remain before *deployment*:

1. **FADCR firmware port** — **DONE 2026-08-17** (`firmware/src/fadcr_router.h`, wired through `lora_manager.cpp`; simulator parity via `tests/fadcr_parity/`). Remaining routing gaps are physical/feature items: per-hop ACK (no ACK layer yet — ETX observes successes only) and a radio gateway bridge (serial egress).
2. **The gateway is a serial printer, not a bridge** — no dedicated gateway build, no IP/storage egress (F9/F10).

See `docs/HARDWARE_FREEZE_DECISION.md` for how these map to the freeze gate.
