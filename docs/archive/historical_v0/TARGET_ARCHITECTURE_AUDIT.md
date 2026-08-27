# Target Architecture Audit — Repository vs. Assam Deployment Target

> **HISTORICAL SNAPSHOT (2026-08-13) — AUDITED 2026-08-16.** Superseded in part by the V1 hardware package and the 865.5 MHz band decision (G12 resolved). See `docs/V1_HARDWARE_ARCHITECTURE.md` + `docs/hardware/` for the current design.

**Date:** 2026-08-13
**Target (as specified):**
- **Sensor Node:** ESP32 · LoRa SX1262 · JSN-SR04T · MPU6050 · Battery · Solar charging
- **Gateway:** ESP32 + LoRa · Optional WiFi backhaul

**Method:** Read-only comparison of every target component against repository content, with live-build evidence. No firmware was modified.
**Evidence tags:** [VERIFIED] = confirmed from repository content or a live build · [INFERRED] = derived logically · [UNKNOWN] = not determinable from the repository.

---

## 1. Comparison matrix

| Target component | Repository reality | Status |
|---|---|---|
| **Sensor Node: ESP32** | `platformio.ini` `esp32s3-devkitc-1` env, `main.cpp` (setup/loop), full pin map (`hal_interface.h:14-27`) | **EXISTS**, but target does not compile as-shipped (2 code errors) |
| **Sensor Node: LoRa SX1262** | `LoRaManager` full driver + `jgromes/RadioLib@^6.5.0` (`lora_manager.cpp:18-72`) | **EXISTS** |
| **Sensor Node: JSN-SR04T** | Real GPIO pulse driver (`sensor_manager.cpp:76-112`) | **PARTIAL** — compiled but unreachable by default (simulated mode), errors reported as "no flood" |
| **Sensor Node: MPU6050** | Real I2C driver (`sensor_manager.cpp:30-48, 114-143`) | **PARTIAL** — same simulated-mode gate; no `Wire.begin()` in the app |
| **Sensor Node: Battery** | ADC read + LiFePO4 curve (`power_manager.cpp:31-71`) | **PARTIAL** — real read, but uncalibrated, no low-voltage cutoff, no charge-state logic |
| **Sensor Node: Solar charging** | `getSolarVoltage()`/`isCharging()` implemented (`power_manager.cpp:73-91`); CN3152 + panel in BOM (`hardware/archive/bill_of_materials_V0.md`) | **PARTIAL → STUB** — functions never called; charger is hardware-doc-only; no power architecture |
| **Gateway: ESP32 + LoRa** | Reusable libraries only: `LoRaManager::pollReceive`, `PacketManager`, `ConfigManager`; serial JSON egress (`telemetry_manager.cpp:140-144`) | **PARTIAL at library level, MISSING as a system** — no gateway firmware, no sink role, no gateway build env |
| **Gateway: Optional WiFi backhaul** | No WiFi/MQTT/HTTP/network code anywhere (grep-verified); BOM lists the board as "Wi-Fi & Bluetooth" (`hardware/archive/bill_of_materials_V0.md`) | **MISSING** |

**Overall verdict:** the repository supports **half of the Sensor Node at the driver level** and **none of the Gateway as a system**. Neither half currently compiles onto real hardware without fixes, and no hardware has ever been assembled (roadmap Phase 1/2 unchecked, `field-tests/` contains only templates).

---

## 2. Sensor Node — component by component

### ESP32 board — EXISTS (blocked)
- `platformio.ini:5-10` defines the `esp32s3-devkitc-1` env (framework=arduino, `TARGET_ESP32`).
- `main.cpp:11-40` implements the expected entry point: global `TelemetryManager node;`, `setup()` → `node.begin()`, `loop()` → `node.update()`.
- **Blockers:** `lora_manager.cpp:139-141` (`injectTestPacket` calls a mock-only `SX1262` method) and `config_manager.cpp:30` (`String` → `std::string`) — both reproduced by `pio run -e esp32s3-devkitc-1`; with both fixed the full build succeeds (RAM 6.5%, Flash 11.0%). [VERIFIED]

### LoRa SX1262 — EXISTS
- Driver covers begin/config, blocking transmit, receive poll with RSSI/SNR, and re-entry to RX (`lora_manager.cpp:18-72`).
- Mesh send/receive/forward logic implemented and unit-tested (`lora_manager.cpp:44-72`; tests PASS).
- **Gap vs target:** none at the driver level. [VERIFIED]

### JSN-SR04T — PARTIAL
- Real driver: 10 µs trigger, `pulseIn` echo with 30 ms timeout, mm conversion, 3 m mounting height (`sensor_manager.cpp:76-112`, `sensor_manager.cpp:41`).
- **Why partial:** (a) `simulatedMode=true` is the config default (`config_manager.cpp:26`), so `begin()` skips all hardware init (`sensor_manager.cpp:22-27`); (b) echo timeout is reported as water level 0 — "dry" — with the failure return value discarded by the caller (`telemetry_manager.cpp:91`); (c) no field calibration exists (roadmap Phase 1 item, unchecked).

### MPU6050 — PARTIAL
- Real driver: `begin(0x68)`, accel/gyro/temp event read, tilt from Z-axis acos with clamping (`sensor_manager.cpp:30-48, 66-79, 114-143`).
- **Why partial:** same simulated-mode gate; `Wire.begin()` never called by the app (I2C init is left to the Adafruit driver [INFERRED]); IMU failure degrades to `temperature = -999.0f` broadcast as real telemetry (`sensor_manager.cpp:146-149`).

### Battery — PARTIAL
- Real: `analogRead(BATTERY_ADC)` on ESP32 (`power_manager.cpp:32`), LiFePO4 3.40→2.80 V percentage curve (`power_manager.cpp:58-71`), test PASS.
- **Why partial:** single calibration constant, no ADC attenuation config (`power_manager.h:15`); no low-voltage cutoff (a cell can be drained below 2.8 V — firmware never acts on its own curve); no runtime charge monitoring.

### Solar charging — PARTIAL → STUB
- Firmware: `getSolarVoltage()` (ADC) and `isCharging()` (solar > battery + 0.3 V) fully implemented (`power_manager.cpp:73-91`) but **zero call sites** [VERIFIED].
- Hardware: solar panel, CN3152 charger, and MOSFETs are BOM entries (`hardware/archive/bill_of_materials_V0.md`); the charger appears only in the block diagram — no board design, no firmware hookup for its status pins.
- **Why not higher:** the target names solar charging as a node component; the repository has its skeleton but no working charge path, and the documented power path (3.2 V cell → DevKitC-1 LDO, no boost) is likely non-functional [INFERRED — board regulator UNKNOWN].

---

## 3. Gateway — component by component

### ESP32 + LoRa (gateway role) — PARTIAL at library level, MISSING as a system
What exists and is reusable:
- `LoRaManager::pollReceive()` (`lora_manager.cpp:49-72`) — a complete SX1262 receive path with RSSI/SNR; exercised by every node.
- `PacketManager::deserializeMesh()` (`packet_manager.cpp:82-110`) — full mesh-packet parsing.
- `ConfigManager` — NVS-backed node config, reusable for gateway settings.
- Serial JSON egress (`telemetry_manager.cpp:140-144`) — the only data-output path in the repo.

What does **not** exist for a gateway:
- No gateway firmware, no gateway build environment, no `GATEWAY` role anywhere in `firmware/src` — every node runs the identical `TelemetryManager` (router + forwarder + alarmer). The only `is_gateway` concept lives in the Python simulator (`simulation/mesh_simulator.py:22, 51-55, 215-223`). [VERIFIED]
- No sink behavior (a gateway would receive-and-stop; the firmware always forwards unique packets up to 5 hops, `lora_manager.cpp:103-108`).
- No unique node identity provisioning — all nodes default to `nodeId = "BB01"` (`config_manager.cpp:17`) with no runtime path to change it, which corrupts dedup across nodes (`lora_manager.cpp:99-101`). A gateway cannot even be distinguished from a sensor node by ID today.
- No data persistence or store-and-forward for the gateway's received data.

### Optional WiFi backhaul — MISSING
- Zero occurrences of WiFi, MQTT, HTTP, or any network stack in the firmware (grep-verified).
- The board itself has WiFi hardware ("Wi-Fi & Bluetooth", `hardware/archive/bill_of_materials_V0.md` row 1), so the capability is board-present but software-absent.
- The only egress of any kind is the wired serial JSON line (`telemetry_manager.cpp:140-144`).
- To satisfy the target's "optional WiFi backhaul", the missing pieces are: WiFi initialization, a transport (protocol unspecified by the target), and a gateway firmware loop that bridges `pollReceive()` → transport. None exist. [VERIFIED absence]

---

## 4. What must be added to meet the target (gap list, no new features)

Derived strictly from the target's own components:

**Sensor Node:**
1. Build fixes so the node compiles: remove/gate `injectTestPacket` (`lora_manager.cpp:139-141`) and fix the `String`→`std::string` assignment (`config_manager.cpp:30`). (2 lines, both verified.)
2. A way to actually run the real sensors: the simulated-mode default (`config_manager.cpp:26`) must be overridable per node — today `setSimulatedMode()` has no call site.
3. Sensor-error propagation: `readSensors()` return value is discarded (`telemetry_manager.cpp:91`); failures must be distinguishable from "no flood" in the payload.
4. A working power path for battery + solar: calibrated ADC, low-voltage cutoff acting on the existing curve, charge state from the existing `isCharging()`/`getSolarVoltage()`, and a hardware power architecture (regulator/boost, charger integration) — the pieces are individually present as code or BOM, but nothing connects them.
5. Hardware assembly and verification of the node (roadmap Phase 1 is unchecked; `field-tests/` has only templates).

**Gateway:**
6. A gateway firmware role/build: LoRa receive-to-egress loop reusing the existing `pollReceive`/`deserializeMesh`, with a distinct role and identity (requires the provisioning in item 2/6 of the node list to also apply here).
7. Per-node identity provisioning (same default-ID problem blocks both node and gateway).
8. For the *optional* WiFi backhaul: WiFi init + a transport + the bridge loop. Entirely absent today.

---

## 5. Conclusion

| Target half | Support level in repository | Verdict |
|---|---|---|
| Sensor Node (ESP32 + LoRa + JSN-SR04T + MPU6050 + battery + solar) | All five device drivers exist; three of five are gated/unwired; target doesn't compile as-shipped; no hardware ever built | **Scaffold-level support — not deployable** |
| Gateway (ESP32 + LoRa, optional WiFi) | Reusable receive/parse libraries only; no role, no firmware, no identity, no WiFi stack | **Not supported — documentation and simulator only** |

The repository's own roadmap agrees: `docs/roadmap.md` Phase 0 (architecture + simulation, done) explicitly precedes Phase 1 (bench hardware, unchecked) and Phase 3 (gateway + dashboard, unchecked). The target architecture is the roadmap's destination; the repository currently delivers the simulation and the library layer of the node, and none of the gateway.
