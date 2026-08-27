# Firmware Architecture

**Target:** ESP32-S3-WROOM-1-N8, SX1262 at 865.5 MHz, LiFePO4 solar buoy, FreeRTOS/ESP-IDF. This is the **target (V2) design**. Existing Arduino JSON mesh code is the current shipped prototype and must not be extended for V1.

> **AUDIT 2026-08-16:** no ESP-IDF/FreeRTOS target exists in this repository — `platformio.ini` builds the Arduino framework (`esp32s3-devkitc-1`), which is what `firmware/src/` actually runs on. Treat this document as the roadmap for the ESP-IDF port, not a description of the shipped firmware (see `docs/CONTRADICTION_REPORT.md` C2).

## 1. Design contracts

- Report pressure-derived water stage, freeboard, tilt, environment, battery, and solar state.
- Normal report period is 300 s. Alarm period is 30 s. The gateway is mains-powered and continuously receives.
- A field node must make progress with no gateway and tolerate brownouts, packet loss, repeated resets, and duplicated traffic.
- One radio owner serializes every SX1262 operation. No task may call RadioLib/SX126x directly.
- Persistent writes are rate-limited. `node_id`, network credentials, OTA manifest, sequence checkpoint, and fault counters are NVS data.

## 2. Hardware binding

| Function | GPIO / interface | Policy |
|---|---|---|
| SX1262 | SPI GPIO8..14, DIO1 GPIO14 | DIO1 ISR only posts an event to `radio_task` |
| Sensors | I2C GPIO4/5, ultrasonic GPIO6/7 | VEXT GPIO15 is enabled before sampling and off before sleep |
| Power telemetry | ADC GPIO2 battery, GPIO1 solar | ADC calibration and divider settling are mandatory |
| Wake sources | RTC timer, SX1262 DIO1 where router/gateway hardware supports it | battery nodes normally use timer wake only |

See [the hardware architecture](hardware/01_final_hardware_architecture.md) for the authoritative pin map and supply design.

## 3. FreeRTOS task split

| Task | Core / priority | Stack | Inputs / responsibility | Deadline |
|---|---:|---:|---|---|
| `supervisor_task` | core 0 / 10 | 4096 B | boot orchestration, state transitions, watchdog policy | 1 s heartbeat |
| `radio_task` | core 0 / 9 | 6144 B | SX1262 init, CAD, RX/TX, ISR events, framing, duty budget | 250 ms while active |
| `mesh_task` | core 0 / 8 | 6144 B | authentication, dedupe, routes, ACK/retry scheduling | 1 s heartbeat |
| `sensor_task` | core 1 / 7 | 6144 B | VEXT, calibrated sensor acquisition, plausibility | one sample cycle |
| `storage_task` | core 1 / 4 | 4096 B | NVS journal/checkpoints, log drain, OTA metadata | 5 s heartbeat |
| `power_task` | core 1 / 6 | 4096 B | ADC, energy mode, wake scheduling, sleep preparation | 1 s heartbeat |
| `ota_task` | core 1 / 3 | 8192 B | authenticated staged OTA receiver and flash writer | only maintenance windows |

Static queues prevent heap fragmentation: sensor result queue 4 x 96 B, inbound frame queue 8 x 300 B, outbound frame queue 8 x 300 B, radio-event queue 16 x 24 B. Use task notifications for DIO1 and sleep barriers. ISR code must not parse packets or perform SPI.

```mermaid
flowchart LR
 S[supervisor_task] --> P[power_task]
 S --> A[sensor_task]
 A --> M[mesh_task]
 R[radio_task] <--> M
 M <--> Q[(frame queues)]
 M --> T[storage_task]
 O[ota_task] <--> M
 O --> T
 P --> S
```

## 4. Boot and operational sequence

1. ROM/bootloader selects the newest **confirmed** OTA image. Application increments RTC `boot_attempt`; a value above 3 enters recovery mode.
2. Start watchdogs, configure all outputs safe, hold VEXT off, initialize NVS, RTC retained state, ADC calibration, and event queues.
3. Validate identity, network key, monotonic frame counter, and persisted OTA state. Missing credentials enters USB commissioning mode, never an open mesh.
4. Initialize SX1262, verify version/configuration, apply regional channel plan and receive calibration. Radio failure records a fault then continues sensing-only.
5. Read battery/solar. Below critical voltage, skip radio and nonessential sensors, schedule deep sleep.
6. Start tasks. Restore state to `NORMAL`, `ALARM`, `DEGRADED`, or OTA resume. Acquire, send/queue telemetry, forward eligible frames, then execute the sleep barrier.

## 5. Memory map and ownership

ESP32-S3-WROOM-1-N8 has 8 MiB flash. Exact partition offsets are implementation controlled, but this layout must fit:

| Region | Size | Contents |
|---|---:|---|
| bootloader + partition table + NVS/PHY | 256 KiB | boot chain, encrypted/config records, RF calibration |
| `otadata` | 8 KiB | active/pending OTA slot and rollback state |
| factory recovery | 1 MiB | minimal signed commissioning/recovery image |
| `ota_0` / `ota_1` | 2.75 MiB each | A/B application images |
| LittleFS log cache | 1 MiB | bounded event/telemetry backlog, circular |
| reserved | remainder | future keys/crash dump expansion |

No dynamic allocation is permitted after `app_main()`. PSRAM is not assumed. Budget internal RAM at build time: task stacks 38 KiB maximum, queues/frame pools 16 KiB, packet crypto/radio work buffers 6 KiB, sensor buffers 4 KiB, leaving at least 80 KiB headroom after ESP-IDF baseline. Store retained wake context in `RTC_SLOW_MEM`: CRC-protected state, next wake epoch, sequence low watermark, alarm hysteresis, and reboot window.

## 6. Watchdog and error recovery

Enable the task watchdog with an 8 s timeout for supervisor, radio, mesh, sensor, power, and storage tasks. Each task feeds only after completing its state-machine step. `ota_task` uses 30 s bounded chunks and feeds between flash operations. Enable the interrupt watchdog at 300 ms. Never disable watchdogs around radio or flash I/O.

| Fault | Immediate action | Escalation |
|---|---|---|
| Sensor I2C timeout / implausible value | power-cycle VEXT, retry once, mark field invalid | after 3 cycles, send fault telemetry and use degraded cadence |
| SX1262 busy/DIO timeout | reset radio and reload config | 3 failures: radio-off sensing mode for 30 min |
| Queue full | drop oldest non-alarm telemetry only | record counter, raise congestion flag |
| NVS/flash failure | stop writes, preserve RAM result | recovery image / USB service on repeated boot failure |
| Brownout | boot after voltage stabilizes | exponential sleep, no OTA or TX below critical threshold |
| Task watchdog reset | RTC crash counter and reason | recovery after >3 resets in 10 min |

## 7. Deep-sleep transaction

```mermaid
sequenceDiagram
 participant S as Supervisor
 participant P as Power
 participant R as Radio
 participant V as VEXT/Sensors
 S->>P: prepare_sleep(next_wake)
 P->>R: stop accepting frames
 R->>R: finish TX or abort, SX1262 sleep
 P->>V: persist sensors, VEXT off
 P->>P: checkpoint counter if threshold crossed
 P->>S: all barriers acknowledged
 S->>S: configure RTC timer and optional DIO1 wake
 S->>S: esp_deep_sleep_start()
 Note over S: reset-like wake, restore RTC state
```

Sleep is rejected if radio DMA is active, a flash write is in progress, or an ACK deadline is within 2 s. The supervisor forces cancellation after a bounded 5 s shutdown, records the reason, then sleeps.

## 8. Build and test gates

Use ESP-IDF as the production target (Arduino may remain a test harness). Require unit tests for codecs, replay window, route selection, retry exhaustion, state transitions, and CRC recovery. Hardware-in-loop tests must verify deep-sleep current, DIO1 wake, radio reset recovery, and brownout recovery. See the companion documents for exact state, protocol, power, and OTA contracts.