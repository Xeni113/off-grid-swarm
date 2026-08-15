# Power Management

## 1. Objectives and assumptions

The node is supplied by a 6 V / 2 W panel, CN3152 LiFePO4 charger, 2 x 3200 mAh LiFePO4 cells in parallel, TPS61023 3.3 V boost, and GPIO15-controlled VEXT. Design for weeks of poor solar input, not panel nameplate capacity. The power manager owns energy classification and is the only component permitted to authorize radio TX, VEXT, OTA, or deep sleep.

## 2. Power domains

| Domain | Sleep state | Active policy |
|---|---|---|
| ESP32-S3 RTC / boost | retained | timer and retained context alive |
| ESP32-S3 digital | deep sleep | 80 MHz normally, 160 MHz only for short crypto/OTA work |
| SX1262 | `SLEEP` with warm start | standby/RX only during scheduled window |
| VEXT sensors | MOSFET off | enable 150 ms before I2C acquisition, disable after |
| Battery/solar ADC dividers | sampled only | use high impedance divider and calibrated ADC |

Put all non-wake GPIOs in a defined low-leakage state before sleep. DIO1 wake must have an external pull policy that does not back-power the radio. Verify actual board sleep current, including regulator, divider, LEDs, and USB circuitry, with an ammeter. The 15 uA repository estimate is a target, not an acceptance result.

## 3. Energy classification

Voltage is temperature/load dependent. Filter 8 ADC samples after 20 ms settle and use the median. Battery thresholds are conservative defaults for LiFePO4 and are configuration-controlled:

| Level | Entry / exit (matches `power_manager.h`) | Firmware restrictions |
|---|---|---|
| `HEALTHY` | >= 3.25 V / < 3.25 V (fast drop < 3.10 V → `CRITICAL` directly) | normal or alarm duty; **no OTA in V1** |
| `CONSERVE` | 3.10 to 3.25 V / >= 3.25 V (below 3.10 V → `CRITICAL`; below 3.00 V → `BROWNOUT_GUARD`) | 900 s normal reporting, no log drain, forwarding only alarms |
| `CRITICAL` | < 3.10 V / >= 3.15 V | 3600 s wake, sensing minimum, no normal TX or forwarding |
| `BROWNOUT_GUARD` | < 3.00 V / >= 3.10 V | VEXT/radio/flash off, timer wake only |

Alarm cannot override `BROWNOUT_GUARD`; a dead battery cannot communicate. The "10-minute moving solar trend may relax CONSERVE" rule is **not implemented in V1** — it is a V2 aspiration. Never relax based on instantaneous solar ADC.

## 4. Wake cycle and budget

```mermaid
sequenceDiagram
 participant RTC as RTC timer
 participant PM as power_task
 participant S as sensors/VEXT
 participant R as SX1262
 RTC->>PM: deep-sleep wake
 PM->>PM: ADC settle, classify energy
 alt radio permitted
  PM->>S: VEXT on, 150 ms settle, sample
  S-->>PM: validated bundle
  PM->>R: wake/configure, send and RX window
  R-->>PM: ACK/result
  PM->>S: VEXT off
 else brownout guard
  PM->>PM: minimum ADC only
 end
 PM->>PM: checkpoint, configure next timer
 PM->>RTC: deep sleep
```

Normal 300 s cycles should target less than 250 mAs: sensor and CPU under 2 s, one typical LoRa TX, and a 2 s RX window. Alarm consumes more, so use the 30 s cadence only while alarm is latched. Calculate airtime from the actual PHY parameters at build/test time and reserve radio energy before TX. Record per-cycle measured active time and radio airtime for field tuning.

## 5. Deep sleep flow

1. `supervisor_task` requests sleep and blocks new work.
2. `power_task` obtains acknowledgements from sensor, mesh, storage, and radio tasks.
3. Finish or cancel a frame based on its ACK deadline. Commit only bounded NVS state: counter reservation, alarm latch, next-wake reason, and fault summary.
4. SX1262 enters sleep, VEXT is off, SPI/I2C/ADC pins are leakage-safe, and TX-enable is low.
5. Arm RTC timer. Battery router nodes may arm DIO1 external wake only when their measured energy budget explicitly allows it.
6. Call `esp_deep_sleep_start()`. Wake is a cold application boot with RTC retained context.

The shutdown deadline is 5 s. A task that fails to acknowledge is faulted, its work is abandoned safely, and sleep proceeds. This guarantees eventual low-power recovery rather than permanent active drain.

## 6. Charging and thermal safeguards

Treat CN3152 status as advisory unless an explicit charger-status pin is designed. Battery ADC is the source of policy. Suspend OTA, reduce TX power/cadence, and record a thermal fault if board/battery temperature is outside the validated cell charging range. Do not infer safe charging from a solar voltage reading. Prevent flash writes in brownout guard and honor ESP32 brownout detector resets.

## 7. Verification acceptance

Measure at 25 C and temperature extremes: deep sleep, sensor acquisition, SX1262 RX, +22 dBm TX, charge/no-charge transitions, and brownout recovery. Acceptance requires no GPIO back-powering with VEXT off, no reset loop at threshold crossings, wake-to-sleep operation at every energy level, and an energy log sufficient to reconcile modeled versus measured mAh/day.