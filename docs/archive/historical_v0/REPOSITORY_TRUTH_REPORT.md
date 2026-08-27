# Repository Truth Report — Off-Grid Swarm V0

> **HISTORICAL SNAPSHOT (2026-08-13) — AUDITED 2026-08-16.** Several claims here no longer hold: serial provisioning now exists (`telemetry_manager.cpp`), the firmware default frequency is 865.5 MHz (not 915), simulated-mode defaults were removed, and the V1 hardware package supersedes the V0 BOM. Treat this document as the V0-era record, not current state.

**Date:** 2026-08-13
**Method:** Read-only source analysis of every file in `firmware/`, `simulation/`, `docs/`, `hardware/`, `research/`, `field-tests/`, plus live verification (ESP32 build attempt, native test compilation/execution, simulator run). Temporary verification patches were applied and reverted; **no repository code was modified**.
**Verification environment:** Windows ARM64 host, VS 18 BuildTools (MSVC 14.51.36231), PlatformIO 6.1.19 in `.venv`, Python 3.11.0.

---

## Classification legend

| Status | Meaning |
|---|---|
| **WORKING** | Executed successfully (native tests / simulator run), or code path is complete and wired |
| **PARTIALLY WORKING** | Logic exists and is testable, but a blocker prevents it from running as intended |
| **STUB** | Functions/skeleton exist but are never called or are placeholders |
| **DEAD CODE** | Fully implemented, zero call sites in production code |
| **DOCUMENTATION ONLY** | Described in docs; no implementation exists anywhere |

## Summary table

| # | Subsystem | Status | One-line verdict |
|---|---|---|---|
| 1 | Sensors | PARTIALLY WORKING | Real drivers exist but simulated mode is the default and errors fabricate data |
| 2 | LoRa communication | PARTIALLY WORKING | Driver complete; ESP32 target does not compile as-shipped |
| 3 | Routing | PARTIALLY WORKING | Dedup + hop limit real and tested; ALOHA mislabeled as CSMA |
| 4 | Mesh networking | PARTIALLY WORKING | Flood routing works in logic/simulation; all nodes default to one ID |
| 5 | Telemetry | WORKING | JSON schema + state machine verified by passing native tests |
| 6 | Configuration | PARTIALLY WORKING | NVS load/save implemented; target-side compile error; no runtime provisioning |
| 7 | Power management | PARTIALLY WORKING | ADC + battery curve verified; rail control exists; no scheduling |
| 8 | Solar charging | STUB | `getSolarVoltage()`/`isCharging()` implemented but never called |
| 9 | Deep sleep | DEAD CODE | `enterDeepSleep()` fully implemented, zero call sites |
| 10 | Data logging | DOCUMENTATION ONLY | No storage/logging code anywhere |
| 11 | Gateway | DOCUMENTATION ONLY | Roadmap Phase 3 (unchecked); exists only as a simulator sink + field-log mention |
| 12 | Dashboard | DOCUMENTATION ONLY | Roadmap Phase 3 (unchecked); no web app |
| 13 | Simulation | WORKING | Python discrete-event simulator executes end-to-end |
| 14 | Test infrastructure | PARTIALLY WORKING | 5 real tests, all pass; as-shipped suite does not compile unmodified |

---

## 1. Sensors

- **Files:** `firmware/src/sensor_manager.{h,cpp}`; pins in `firmware/include/hal_interface.h:34-40`
- **Entry points:** `SensorManager::begin(bool simulationMode)` (`sensor_manager.cpp:17`), `SensorManager::readSensors()` (`sensor_manager.cpp:50`); called from `TelemetryManager::begin()` (`telemetry_manager.cpp:39`) and `TelemetryManager::collectAndSend()` (`telemetry_manager.cpp:91`)
- **Status:** PARTIALLY WORKING
- **Evidence:**
  - Real JSN-SR04T GPIO pulse read implemented (`sensor_manager.cpp:76-112`, `pulseIn` with 30 ms timeout ≈ 5 m range).
  - Real MPU6050 I2C init + accelerometer/gyro read implemented (`sensor_manager.cpp:30-48, 114-143`).
  - **But** `ConfigManager` defaults `simulatedMode = true` (`config_manager.cpp:26`), so `begin()` short-circuits to fake mode (`sensor_manager.cpp:22-27`) and `readSensors()` returns sine-wave water levels (`sensor_manager.cpp:52-62`). As shipped, every node fabricates data.
  - Echo timeout → `_waterLevelMm = 0` + `success = false` (`sensor_manager.cpp:106-112`), and the caller discards the return value (`telemetry_manager.cpp:91`) — a broken sensor reads as "no flood".
  - MPU6050 absence → `_temperature = -999.0f` broadcast as real telemetry (`sensor_manager.cpp:146-149`).
- **Missing dependencies:** None — `adafruit/Adafruit MPU6050@^2.2.6` and `adafruit/Adafruit Unified Sensor@^1.1.14` are declared in `platformio.ini` `lib_deps` and resolve during the ESP32 build.
- **Blocking issues:** (a) simulated mode by default; (b) sensor errors are silent and reported as valid data; (c) no `Wire.begin()` call anywhere (grep-verified) — I2C init depends on platform defaults; (d) hardware is breadboard-only — no electrical verification exists (roadmap Phase 1 unchecked).

## 2. LoRa communication

- **Files:** `firmware/src/lora_manager.{h,cpp}`, pins `hal_interface.h:18-23`; RadioLib via `platformio.ini` (`jgromes/RadioLib@^6.5.0`)
- **Entry points:** `LoRaManager::begin()` (`lora_manager.cpp:18`), `transmitRaw()` (`lora_manager.cpp:36`), `pollReceive()` (`lora_manager.cpp:49`); called from `telemetry_manager.cpp:42, 96, 117`
- **Status:** PARTIALLY WORKING
- **Evidence:**
  - SX1262 init, blocking transmit, receive poll with RSSI/SNR all implemented against real RadioLib API (`lora_manager.cpp:18-72`).
  - **The ESP32 target does not compile as-shipped:** `LoRaManager::injectTestPacket()` calls `_radio->mockInjectReceivedPacket(...)` (`lora_manager.cpp:139-141`), a method that exists only in the host mock `firmware/test/mocks/RadioLib.h` — verified by an actual `pio run -e esp32s3-devkitc-1` failure (`error: 'class SX1262' has no member named 'mockInjectReceivedPacket'`) and against the official RadioLib `SX1262` class reference.
  - With that one line removed the full ESP32 build succeeded: RAM 6.5% (21268/327680 B), Flash 11.0% (368601/3342336 B).
- **Missing dependencies:** None (RadioLib downloaded fine during the verification build).
- **Blocking issues:** (a) `injectTestPacket` compile blocker; (b) blocking TX means the node is deaf during every transmit; (c) no carrier sensing — see Routing.

## 3. Routing

- **Files:** `firmware/src/lora_manager.{h,cpp}` (`processMeshRouting`, `isDuplicate`, `addToSeenCache`), `firmware/src/telemetry_manager.cpp` (`handleIncomingPackets`)
- **Entry points:** `LoRaManager::processMeshRouting()` (`lora_manager.cpp:74`), called from `TelemetryManager::handleIncomingPackets()` (`telemetry_manager.cpp:66`)
- **Status:** PARTIALLY WORKING
- **Evidence:**
  - Deduplication by `(nodeId, seq)` with a 32-slot FIFO cache — real and unit-tested (`lora_manager.h:32`, `lora_manager.cpp:112-131`; test `test_lora_mesh_deduplication` PASS).
  - Hop limit 5 prevents infinite loops (`lora_manager.cpp:103-108`; test asserts hop-count drop PASS).
  - **But** the collision avoidance is a random `delay(100 + millis()%400)` (`telemetry_manager.cpp:86-87`) — pure ALOHA with no listen-before-talk, while `docs/architecture.md:83` ("CSMA/CA Backoff") and `README.md:39,73` claim CSMA. The SX1262 is never used for channel activity sensing.
  - 32-slot cache evicts old entries — at 100 nodes × 5-min intervals the cache covers well under an hour of traffic, after which duplicates are re-forwarded.
- **Missing dependencies:** None.
- **Blocking issues:** (a) no CSMA despite documentation; (b) no ACK/retransmission; (c) cache undersized for network traffic; (d) `seq` is `uint16_t` and wraps (~227 days at 288 packets/day/node).

## 4. Mesh networking

- **Files:** `firmware/src/telemetry_manager.cpp` (forwarding loop), `firmware/src/lora_manager.cpp` (flood broadcast), `simulation/mesh_simulator.py` (network model)
- **Entry points:** `TelemetryManager::handleIncomingPackets()` (`telemetry_manager.cpp:52`), `LoRaManager::sendTelemetryMesh()` (`lora_manager.cpp:44`)
- **Status:** PARTIALLY WORKING
- **Evidence:**
  - Flood routing is implemented: every unique packet is rebroadcast once, hop-bounded to 5 (`lora_manager.cpp:99-108`, `telemetry_manager.cpp:66-121`).
  - The simulator models this behavior and runs end-to-end (executed: packet reaches GATEWAY sink; see `simulation/mesh_simulator.py:215-223`).
  - **But** all nodes default to `nodeId = "BB01"` (`config_manager.cpp:17`) with no runtime provisioning (`setNodeId()` has no production call site), so cross-node dedup collapses: the second of two same-ID/same-seq packets is dropped as a duplicate (`lora_manager.cpp:99-101`).
  - Node is deaf during every backoff delay and transmit (blocking code in `telemetry_manager.cpp:89,96`).
- **Missing dependencies:** None.
- **Blocking issues:** (a) shared default node ID; (b) ALOHA collisions at scale; (c) no alarm flag or priority in the payload.

## 5. Telemetry

- **Files:** `firmware/src/packet_manager.{h,cpp}`, `firmware/src/telemetry_manager.{h,cpp}`
- **Entry points:** `PacketManager::serializeTelemetry/deserializeTelemetry/serializeMesh/deserializeMesh` (`packet_manager.cpp:6,30,56,82`); `TelemetryManager::update()` (`telemetry_manager.cpp:61`) → `collectAndSend()` (`telemetry_manager.cpp:122`)
- **Status:** WORKING
- **Evidence:**
  - JSON schema (`node`, `water`, `battery`, `temp`, `tilt`, `timestamp`; mesh adds `seq`, `hops`) implemented in `packet_manager.cpp` and verified by passing native tests (`test_packet_manager_telemetry_serialization`, `test_packet_manager_mesh_serialization` — both PASS).
  - Serial gateway egress implemented (`telemetry_manager.cpp:140-144`).
  - Alarm state machine implemented (threshold + 30° tilt, interval switch 5 min → 30 s; `telemetry_manager.cpp:95-105`, defaults `config_manager.cpp:23-24`).
  - Test execution: `5 Tests 0 Failures 0 Ignored` (MSVC-compiled native binary, exit 0).
- **Missing dependencies:** None.
- **Blocking issues:** (a) only runs on the ESP32 target after the LoRa compile fix; (b) no error/alarm flag in the payload — a receiving gateway cannot distinguish "no flood" from "sensor dead"; (c) `deserializeTelemetry()` has no production call site (RX path uses `deserializeMesh` only).

## 6. Configuration

- **Files:** `firmware/src/config_manager.{h,cpp}`, mock `firmware/test/mocks/Preferences.h`
- **Entry points:** `ConfigManager::begin()` (`config_manager.cpp:31`), `updateConfig()` (`config_manager.cpp:60`), `setNodeId()` (`config_manager.cpp:77`), `setSimulatedMode()` (`config_manager.cpp:85`)
- **Status:** PARTIALLY WORKING
- **Evidence:**
  - NVS namespace `offgrid_swarm`, 11 keys loaded/saved with defaults (`config_manager.cpp:31-57`); defaults test PASS.
  - **ESP32 compile blocker:** `_config.nodeId = _prefs.getString("node_id", ...)` (`config_manager.cpp:30`) — Arduino `Preferences::getString` returns `String`, no `operator=` for `std::string`; verified by `pio run` failure. Fix is `std::string(...c_str())` (verified builds).
  - `updateConfig()`/`setNodeId()`/`setSimulatedMode()` have **no production call sites** — no serial/OTA provisioning exists, so a deployed node's config is whatever was flashed (defaults: node "BB01", 915 MHz, simulated).
- **Missing dependencies:** None.
- **Blocking issues:** (a) target-side compile error; (b) no runtime reconfiguration path; (c) defaults unsuitable for field use (shared ID, simulated mode, 915 MHz — see Mesh networking / Sensors).

## 7. Power management

- **Files:** `firmware/src/power_manager.{h,cpp}`, pins `hal_interface.h:41-43`
- **Entry points:** `PowerManager::begin()` (`power_manager.cpp:10`), `setPeripheralPower()` (`power_manager.cpp:24`), `getBatteryVoltage/Percentage()` (`power_manager.cpp:41,58`); called from `telemetry_manager.cpp:35,37,71,99`
- **Status:** PARTIALLY WORKING
- **Evidence:**
  - Vext rail MOSFET control implemented and exercised (on at boot `telemetry_manager.cpp:37`, on at each collection `telemetry_manager.cpp:99`; **never turned off**).
  - 12-bit ADC config + battery % LiFePO4 curve implemented (`power_manager.cpp:16-18,58-71`); battery test PASS (native mock drains 3.32 V → 2.8 V → resets).
  - ADC calibration is a single constant (`6.2f/4095.0f`, `power_manager.h:15`) with no attenuation setting or per-unit calibration — accuracy unverified.
  - ESP32 analog path never executed on hardware (no board bring-up evidence; roadmap Phase 1 unchecked).
- **Missing dependencies:** None.
- **Blocking issues:** (a) rail never powered down → continuous tens-of-mA draw; (b) no scheduling integration with sleep; (c) uncalibrated ADC; (d) no low-voltage cutoff — cell can be deep-discharged.

## 8. Solar charging

- **Files:** `firmware/src/power_manager.{h,cpp}` (`getSolarVoltage`, `isCharging`), `hardware/archive/bill_of_materials_V0.md` (panel), `docs/roadmap.md` (CN3152 charger, Phase 2)
- **Entry points:** `PowerManager::getSolarVoltage()` (`power_manager.cpp:73`), `PowerManager::isCharging()` (`power_manager.cpp:88`)
- **Status:** STUB
- **Evidence:**
  - Both functions are fully implemented (ADC read + diode-drop comparison) but **zero call sites** anywhere in production code (grep-verified).
  - The solar charger IC (CN3152) is a hardware/PCB item only — roadmap Phase 2, unchecked; no electrical design in the repo.
- **Missing dependencies:** Charge-controller hardware (not yet designed).
- **Blocking issues:** Solar harvesting is not part of any firmware decision loop; a node with solar would never know or act on charge state.

## 9. Deep sleep

- **Files:** `firmware/src/power_manager.{h,cpp}` (`enterDeepSleep`)
- **Entry points:** `PowerManager::enterDeepSleep(sleepDurationMs, wakeGpio)` (`power_manager.cpp:101`)
- **Status:** DEAD CODE
- **Evidence:**
  - Fully implemented for ESP32: rail shutdown, `esp_sleep_enable_timer_wakeup`, optional `ext0` GPIO wake (`power_manager.cpp:101-119`).
  - **Zero call sites** in `firmware/src` (grep-verified). `loop()` (`main.cpp:36-39`) runs the state machine forever with only `delay(10)`.
- **Missing dependencies:** None.
- **Blocking issues:** The node never sleeps; the docs' low-power claims (target < 20 µA, roadmap Phase 1) are unimplemented.

## 10. Data logging

- **Files:** None.
- **Entry points:** None.
- **Status:** DOCUMENTATION ONLY
- **Evidence:** No SD card, filesystem, flash-logging, or CSV code anywhere (grep for SD/logging/File across the tree: zero firmware matches). The only logging is `Serial.println` console output.
- **Missing dependencies:** A storage device/driver, if ever planned.
- **Blocking issues:** No on-node record of sensor history; if LoRa egress fails, data is lost permanently.

## 11. Gateway

- **Files:** `docs/roadmap.md:42-48` (Phase 3, unchecked), `simulation/mesh_simulator.py:15,22,215-223` (a "GATEWAY" sink node), `field-tests/test_log_template.md:21` (mention of a Receive/Gateway Node)
- **Entry points:** None in firmware.
- **Status:** DOCUMENTATION ONLY
- **Evidence:** Roadmap Phase 3 "Gateway Node Integration" (LoRa receiver + LTE-M/NB-IoT/WiFi bridge) is an unchecked checkbox; no gateway firmware, cellular/WiFi/MQTT/HTTP code exists (grep-verified).
- **Missing dependencies:** Cellular/WiFi module, internet bridge, gateway firmware.
- **Blocking issues:** No mechanism to get data off the mesh — the serial JSON output (`telemetry_manager.cpp:140-144`) is the only egress.

## 12. Dashboard

- **Files:** `docs/roadmap.md:45` (Phase 3, unchecked: "Web Dashboard" — Grafana or custom web app)
- **Entry points:** None.
- **Status:** DOCUMENTATION ONLY
- **Evidence:** Unchecked roadmap item; no web app, HTML, or dashboard code exists anywhere in the tree.
- **Missing dependencies:** Web framework/host, gateway data feed.
- **Blocking issues:** Entirely dependent on the (absent) Gateway subsystem.

## 13. Simulation

- **Files:** `simulation/mesh_simulator.py`, `simulation/README.md`
- **Entry points:** `python simulation/mesh_simulator.py` (pure Python, stdlib only)
- **Status:** WORKING
- **Evidence:** Executed end-to-end with `.venv/Scripts/python.exe` — models 15 nodes + gateway on a 2.3 km grid, retransmission with 100–500 ms backoff, packet loss, hop limit; prints paths reaching the gateway (`mesh_simulator.py:132-138,215-223`).
- **Missing dependencies:** None (stdlib only).
- **Blocking issues:** The simulator's assumptions (backoff, loss) match the firmware's ALOHA behavior, but the firmware's seen-cache eviction and shared-default node ID are not modeled.

## 14. Test infrastructure

- **Files:** `firmware/test/test_native.cpp`, `firmware/test/mocks/{Arduino,Preferences,RadioLib,Adafruit_MPU6050}.h`, `firmware/platformio.ini` (`[env:native]`, Unity via the test framework)
- **Entry points:** `pio test -e native`; test `main()` at `test_native.cpp:154-162` (5 `RUN_TEST` calls)
- **Status:** PARTIALLY WORKING
- **Evidence:**
  - The tests are **real, not placeholders** — substantive assertions (JSON content, deserialization, hop-limit drop, dedup rejection, battery range).
  - Compiled with MSVC (`cl` 14.51.36231, `/std:c++17 /DTARGET_NATIVE`) + Unity + ArduinoJson: **5 Tests 0 Failures 0 Ignored, exit 0**.
  - **As-shipped the suite does not compile:** `MockSerial` lacks `print(unsigned int)`/`println(unsigned int)`, so `Serial.print(uint32_t)` (`power_manager.cpp:96`, `telemetry_manager.cpp:89`) is ambiguous between `print(int)` and `print(double)` — reproduced on MSVC; the same same-rank ambiguity applies to gcc [INFERRED — no gcc host available to confirm].
  - `pio test -e native` itself cannot run on this host: PlatformIO's native env hardcodes `gcc`/`g++` (`~/.platformio/platforms/native/builder/main.py` → `env.Tool("gcc")`) and no gcc/g++/clang/zig/tcc exists on this Windows ARM64 machine (all probed).
- **Missing dependencies:** A gcc toolchain for `pio test`; the one-line MockSerial overload fix.
- **Blocking issues:** (a) mock overload gap; (b) host lacks gcc; (c) no hardware-in-the-loop tests, no ESP32 test env; (d) tests cover only packet/config/power/dedup — no coverage of the state machine, sensor math, or power rail logic.

---

## Appendix A — Verification evidence (live runs this session and the prior audit)

| Item | Result |
|---|---|
| `pio run -e esp32s3-devkitc-1` (as-shipped) | **FAILS** — `lora_manager.cpp:140`: `SX1262 has no member named 'mockInjectReceivedPacket'`; `config_manager.cpp:30`: `no match for 'operator=' (std::string = String)` |
| Same build, with the two one-line fixes | **SUCCESS** — RAM 6.5% (21268/327680 B), Flash 11.0% (368601/3342336 B) |
| Native tests, MSVC build | **5 Tests, 0 Failures, 0 Ignored, exit 0** (after the MockSerial `unsigned int` overload fix) |
| `simulation/mesh_simulator.py` | Runs; gateway receives BB01's packet across multiple paths |
| Repo hygiene | Not a git repository; no `LICENSE` (README claims MIT); no `.gitignore`; `.venv/`, `.pio/`, `.freebuff/` unexcluded |
| Watchdog / reboot / `Wire.begin` / SD / WiFi / MQTT / HTTP | Zero occurrences in `firmware/src` (grep-verified) |

All temporary verification patches (two firmware lines + one mock overload) were reverted; the repository is byte-for-byte back to its original state apart from PlatformIO build artifacts under `firmware/.pio/`.

## Appendix B — Truth summary

- **Actually runs today:** the Python simulator; the native unit-test binary (after the one mock fix); the ESP32 firmware (after the two one-line fixes).
- **Documented but absent:** Gateway, dashboard, data logging, deep-sleep-based power budgeting, CSMA/CA (docs claim it; code does ALOHA), solar charging integration, field tests (only templates exist), custom PCB/enclosure (roadmap).
- **Simulated only:** all sensor data (default `simulatedMode=true`), battery/solar readings on host builds.
- **Dead code:** `enterDeepSleep()`, `getSolarVoltage()`, `isCharging()`, `updateConfig()`, `setNodeId()`, `setSimulatedMode()`, `deserializeTelemetry()`, `injectTestPacket()` (also a build breaker).
- **UNKNOWN (no evidence in repo):** real hardware behavior (no board bring-up, no power measurements, no field logs), ADC accuracy, actual LoRa range, battery life.
