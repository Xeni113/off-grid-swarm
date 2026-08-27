# Node State Machine

This document defines the supervisor state machine for battery nodes, router-capable solar nodes, and gateways. State is held in CRC-protected RTC memory and reconciled with NVS after every successful boot.

## States and transitions

```mermaid
stateDiagram-v2
 [*] --> BOOT
 BOOT --> COMMISSIONING: identity/key absent
 BOOT --> RECOVERY: rollback/crash threshold
 BOOT --> ENERGY_CHECK: self-test passes
 ENERGY_CHECK --> CRITICAL_SLEEP: Vbat < 3.00 V
 ENERGY_CHECK --> ACQUIRE: sufficient energy
 ACQUIRE --> NORMAL: valid, no alarm
 ACQUIRE --> ALARM: threshold/hysteresis breached
 NORMAL --> TX_RX_WINDOW
 ALARM --> TX_RX_WINDOW
 TX_RX_WINDOW --> NORMAL: normal interval due
 TX_RX_WINDOW --> ALARM: alarm persists
 NORMAL --> DEGRADED: repeated sensor/radio fault
 ALARM --> DEGRADED: critical component fault
 DEGRADED --> NORMAL: 3 healthy cycles
 DEGRADED --> CRITICAL_SLEEP: energy critical
 NORMAL --> OTA_STAGING: authenticated campaign
 OTA_STAGING --> REBOOT_PENDING: image verified
 REBOOT_PENDING --> BOOT
 NORMAL --> DEEP_SLEEP
 ALARM --> DEEP_SLEEP
 DEGRADED --> DEEP_SLEEP
 CRITICAL_SLEEP --> DEEP_SLEEP
 DEEP_SLEEP --> BOOT
 RECOVERY --> COMMISSIONING
 COMMISSIONING --> BOOT: provisioned
```

| State | Entry action | Exit condition | Radio policy |
|---|---|---|---|
| `BOOT` | validate reset reason, retained CRC, partitions, config | initialization complete | off until configured |
| `COMMISSIONING` | USB-only authenticated provisioning | key, node ID, region, thresholds saved | mesh RX/TX disabled |
| `ENERGY_CHECK` | measure settled battery/solar, classify energy | level selected | off |
| `ACQUIRE` | VEXT on, settle 150 ms, read sensors, validate | sample bundle or timeout | off |
| `NORMAL` | calculate stage and queue status | 300 s cadence unless alarm | bounded TX/RX window |
| `ALARM` | latch event, 30 s cadence, attach severity | clear only after 3 below-clear samples | priority TX/RX window |
| `DEGRADED` | suppress unreliable fields, publish fault bitmap | three healthy cycles or critical energy | only essential frames |
| `CRITICAL_SLEEP` | persist minimum fault state | timer wake | no TX, no forwarding |
| `OTA_STAGING` | receive chunks only under power policy | image SHA-256 verified | campaign windows only |
| `RECOVERY` | boot factory recovery partition | signed service/provision action | USB only by default |

## Flood decision and data plausibility

Pressure stage is corrected using BME280 pressure and installation datum. Do not infer river stage from a buoy-mounted ultrasonic sensor. A sample is valid only if: pressure conversion completes, pressure is within sensor limits, rate of change is plausible, barometer is present or marked unavailable, and tilt/freeboard pass sensor-specific bounds.

- Enter `ALARM` when stage >= configured `alarm_enter_mm`, stage rise rate >= `rise_rate_enter_mm_h`, tilt >= 30 degrees, or enclosure ingress/fault policy demands it.
- Clear a stage/rise alarm only when all active triggers are below their `*_clear` thresholds for three consecutive acquisitions. `clear < enter` provides hysteresis.
- `ALARM` is latched across reset. An alarm telemetry frame is sent immediately, then retransmitted according to `MESH_PROTOCOL.md`.

## Timing policy

| Mode | Wake / report | Post-TX RX window | Forward window | Sensor retries |
|---|---:|---:|---:|---:|
| Normal leaf | 300 s | 2 s | none by default | 1 |
| Normal router | 300 s plus scheduled rendezvous | 4 s | 12 s | 1 |
| Alarm leaf | 30 s | 5 s | none by default | 2 |
| Alarm router | 30 s plus rendezvous | 8 s | 20 s | 2 |
| Degraded | 900 s | 2 s essential only | no non-alarm forwarding | 0 |
| Critical | 3600 s | 0 | 0 | 0 |

A deployment selects either timer-synchronized router rendezvous or always-on gateway/router behavior. Battery nodes are never expected to provide continuous mesh relay.

## Event priority and failure rules

Priority order is: emergency command/OTA abort, alarm telemetry, ACK, route control, normal telemetry, log transfer, OTA data. A full queue evicts only the oldest normal telemetry, never alarm or control frames. An unacknowledged alarm remains in the persistent outbound journal through retry exhaustion, then is retried on the next wake with a `DELAYED` status bit.

Every transition is recorded as `(old_state, event, new_state, reset_reason)` in a bounded event journal. If the supervisor cannot reach a legal state within 15 s after wake, it records `BOOT_TIMEOUT` and deep sleeps for 60 s. This avoids reset storms while preserving energy.