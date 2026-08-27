# Bring-Up Procedure — Off-Grid Swarm V1 (Frozen Hardware)

**Date:** 2026-08-19
**Hardware Freeze Version:** V1.0
**Target:** ESP32-WROOM-32 + EBYTE E22-400T22S + Sensors

> **CRITICAL:** This procedure assumes the wiring from `docs/WIRING_DOCUMENTATION_V1.md` and pin map from `docs/HARDWARE_INTEGRATION_PACKAGE_V1.md`. Do NOT proceed without verifying wiring first.

---

## Stage 0 — Bench Setup (Safety First)

### 0.1 Equipment Required

| Item | Purpose | Notes |
|---|---|---|
| Bench power supply | Initial power-on | 3.3V, current-limited to 100mA |
| Multimeter | Voltage/current measurements | DC, 0.1mA resolution |
| Oscilloscope (optional) | Signal verification | I2C, UART, echo pulses |
| USB-Serial adapter | Programming/debug | CH340 or CP2102 |
| ESP32 DevKit cable | USB connection | Micro-USB or USB-C |
| Jumper wires | Breadboard connections | Solid-core, 22AWG |
| E22-400T22S module | LoRa radio | With antenna connected! |
| 433 MHz antenna | RF | **Connect before power-on** |

### 0.2 Safety Precautions

- [ ] **Never connect battery until Stage 1 is complete**
- [ ] **Never power on without antenna connected to E22** (can damage PA)
- [ ] **Verify all GND connections before power-on**
- [ ] **Current-limit bench supply to 100mA initially**
- [ ] **Keep Li-ion cells away from metal objects** (short-circuit risk)

### 0.3 Initial Measurements (Before Power-On)

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| 3.3V rail to GND (resistance) | > 10kΩ | ______ | □ |
| VBAT rail to GND (resistance) | > 1kΩ | ______ | □ |
| I2C SDA to 3.3V (resistance) | ~4.7kΩ | ______ | □ |
| I2C SCL to 3.3V (resistance) | ~4.7kΩ | ______ | □ |
| No shorts between rails | 0Ω expected | ______ | □ |

---

## Stage 1 — ESP32-WROOM-32 Validation

**Objective:** Verify ESP32 boots, serial works, and basic GPIO functions.

### 1.1 Power-On (Bench Supply)

```
Procedure:
1. Set bench supply to 3.3V, 100mA limit
2. Connect to ESP32 VIN and GND
3. Observe current draw: expect 30-50mA (boot), then 20-30mA (idle)
4. If current > 200mA: POWER OFF immediately (check for shorts)
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Supply current (boot) | 30-50mA | ______ mA | □ |
| Supply current (idle) | 20-30mA | ______ mA | □ |
| 3.3V at ESP32 3V3 pin | 3.3V ± 0.1V | ______ V | □ |
| 3.3V at E22 VCC pin | 3.3V ± 0.1V | ______ V | □ |

### 1.2 Serial Communication

```
Procedure:
1. Connect USB-Serial adapter (TX→GPIO3, RX→GPIO1, GND→GND)
2. Open serial monitor: 115200 baud, 8N1
3. Press RST button on ESP32
4. Observe boot messages
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Boot messages appear | Yes | ______ | □ |
| No garbage characters | Clean ASCII | ______ | □ |
| ESP32 chip ID visible | Yes | ______ | □ |

### 1.3 GPIO Test (Blink LED)

```
Procedure:
1. Flash test sketch: blink GPIO 2 LED every 500ms
2. Observe LED blinking
3. Verify timing with oscilloscope (optional)
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| LED blinks | Yes | ______ | □ |
| Timing accurate | 500ms ± 10ms | ______ | □ |
| No crashes | Stable | ______ | □ |

### 1.4 ADC Test (Battery Input)

```
Procedure:
1. Apply 3.7V to battery divider (100k/100k)
2. Read ADC on GPIO 36
3. Calculate expected value: 3.7V / 2 = 1.85V at ADC
4. Verify firmware reading matches
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Voltage at GPIO 36 | 1.85V | ______ V | □ |
| ADC raw value | ~2280 (12-bit) | ______ | □ |
| Calculated battery % | ~50% | ______% | □ |

### 1.5 I2C Bus Test (No Devices)

```
Procedure:
1. Verify pull-ups present (4.7kΩ on SDA/SCL)
2. Scan I2C bus (should find no devices yet)
3. Verify SDA/SCL idle HIGH
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| SDA idle voltage | 3.3V | ______ V | □ |
| SCL idle voltage | 3.3V | ______ V | □ |
| I2C scan result | 0 devices | ______ | □ |

### Stage 1 Completion Checklist

- [ ] ESP32 boots successfully
- [ ] Serial communication works
- [ ] GPIO 2 LED blinks
- [ ] ADC reads battery voltage correctly
- [ ] I2C bus idle HIGH
- [ ] No crashes or resets

---

## Stage 2 — BMP280 Validation

**Objective:** Verify BMP280 barometric pressure sensor.

### 2.1 I2C Detection

```
Procedure:
1. Power off ESP32
2. Connect BMP280 breakout to I2C bus (SDA=GPIO21, SCL=GPIO22)
3. Verify SDO pin to GND (address 0x76)
4. Power on ESP32
5. Run I2C scanner
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| BMP280 detected | Address 0x76 | ______ | □ |
| No other devices | Only 0x76 | ______ | □ |

### 2.2 Temperature Reading

```
Procedure:
1. Initialize BMP280
2. Read temperature
3. Compare with room temperature (±2°C)
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Temperature | 20-30°C | ______ °C | □ |
| Accuracy | ±2°C | ______ | □ |

### 2.3 Pressure Reading

```
Procedure:
1. Read barometric pressure
2. Verify within sea-level range (950-1050 hPa)
3. Compare with weather service value (optional)
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Pressure | 950-1050 hPa | ______ hPa | □ |
| Accuracy | ±1 hPa | ______ | □ |

### 2.4 Humidity Field

```
Procedure:
1. Read humidity from BMP280
2. Verify: BMP280 has NO humidity sensor
3. Expected: humidity = 0 or NaN
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Humidity value | 0 or NaN | ______ | □ |
| No crash | Stable | ______ | □ |

### 2.5 Power Consumption

```
Procedure:
1. Measure current with BMP280 active
2. Measure current with BMP280 in sleep mode
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Active current | 2-3 mA | ______ mA | □ |
| Sleep current | 0.1-1 µA | ______ µA | □ |

### Stage 2 Completion Checklist

- [ ] BMP280 detected at I2C address 0x76
- [ ] Temperature reading reasonable
- [ ] Pressure reading reasonable
- [ ] Humidity field = 0 (expected)
- [ ] Power consumption within spec

---

## Stage 3 — MPU6050 Validation

**Objective:** Verify MPU6050 accelerometer/gyroscope.

### 3.1 I2C Detection

```
Procedure:
1. Power off ESP32
2. Connect MPU6050 breakout to I2C bus (same as BMP280)
3. Verify AD0 pin to GND (address 0x68)
4. Power on ESP32
5. Run I2C scanner
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| MPU6050 detected | Address 0x68 | ______ | □ |
| BMP280 still detected | Address 0x76 | ______ | □ |

### 3.2 Accelerometer Test

```
Procedure:
1. Initialize MPU6050
2. Place sensor flat on table
3. Read accelerometer values
4. Verify: Z ≈ 9.8 m/s², X/Y ≈ 0
5. Tilt sensor 45° and verify tilt angle
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Z accel (flat) | 9.6-10.0 m/s² | ______ | □ |
| X accel (flat) | ±0.2 m/s² | ______ | □ |
| Y accel (flat) | ±0.2 m/s² | ______ | □ |
| Tilt angle (45°) | 40-50° | ______° | □ |

### 3.3 Gyroscope Test

```
Procedure:
1. Read gyroscope values (should be near 0 when still)
2. Rotate sensor and verify gyro values change
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Gyro (still) | ±5 °/s | ______ | □ |
| Gyro (rotating) | ±100+ °/s | ______ | □ |

### 3.4 Temperature Reading

```
Procedure:
1. Read MPU6050 internal temperature
2. Compare with room temperature (±3°C)
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Temperature | 20-30°C | ______ °C | □ |

### 3.5 Power Consumption

```
Procedure:
1. Measure current with MPU6050 active
2. Measure current with MPU6050 in sleep mode
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Active current | 3-4 mA | ______ mA | □ |
| Sleep current | 5 µA | ______ µA | □ |

### Stage 3 Completion Checklist

- [ ] MPU6050 detected at I2C address 0x68
- [ ] Both sensors detected on same bus (no conflict)
- [ ] Accelerometer readings accurate
- [ ] Gyroscope readings responsive
- [ ] Temperature reading reasonable
- [ ] Power consumption within spec

---

## Stage 4 — GPS Validation (Optional V1)

**Objective:** Verify u-blox Neo-6M GPS module.

> **Note:** GPS is optional for V1. Skip this stage if GPS is not fitted.

### 4.1 Power and Connection

```
Procedure:
1. Connect Neo-6M to VEXT rail (3.3V switched)
2. Connect TX → GPIO 34 (input-only)
3. Power on ESP32
4. Enable VEXT (GPIO 25 HIGH)
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Neo-6M VCC | 3.3V | ______ V | □ |
| Neo-6M TX idle | 3.3V | ______ V | □ |

### 4.2 NMEA Sentence Reception

```
Procedure:
1. Open serial monitor on GPIO 34
2. Wait for GPS fix (cold start: 2-5 minutes)
3. Observe NMEA sentences (GPGGA, GPRMC)
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| NMEA sentences | $GPGGA, $GPRMC | ______ | □ |
| Fix quality | 1 (GPS fix) | ______ | □ |
| Satellites tracked | ≥ 4 | ______ | □ |

### 4.3 Position Accuracy

```
Procedure:
1. Record latitude/longitude
2. Compare with known position (±10m)
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Latitude | Within 10m | ______ | □ |
| Longitude | Within 10m | ______ | □ |

### 4.4 Power Consumption

```
Procedure:
1. Measure current with GPS active (acquiring fix)
2. Measure current with GPS in sleep mode
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Active current | 30-50 mA | ______ mA | □ |
| Sleep current | 10 µA | ______ µA | □ |

### Stage 4 Completion Checklist

- [ ] Neo-6M powered from VEXT
- [ ] NMEA sentences received
- [ ] GPS fix acquired
- [ ] Position accuracy acceptable
- [ ] Power consumption within spec

---

## Stage 5 — JSN-SR04T Validation

**Objective:** Verify waterproof ultrasonic water level sensor.

### 5.1 Power and Connection

```
Procedure:
1. Connect JSN-SR04T to VEXT rail (3.3V switched)
2. Connect TRIG → GPIO 5
3. Connect ECHO → GPIO 18
4. Power on ESP32
5. Enable VEXT (GPIO 25 HIGH)
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| JSN-SR04T VCC | 3.3V | ______ V | □ |
| ECHO idle | 0V | ______ V | □ |

### 5.2 Distance Measurement

```
Procedure:
1. Place sensor at known distance from target (e.g., 500mm)
2. Send 10µs trigger pulse
3. Measure echo pulse width
4. Calculate distance: distance_mm = echo_us / 5.8
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Echo pulse | 2900 µs (500mm) | ______ µs | □ |
| Calculated distance | 490-510 mm | ______ mm | □ |
| Accuracy | ±5mm | ______ | □ |

### 5.3 Range Test

```
Procedure:
1. Measure at multiple distances: 100mm, 300mm, 500mm, 1000mm
2. Verify linearity
```

| Distance | Expected | Actual | Pass/Fail |
|---|---|---|---|
| 100mm | 95-105mm | ______ mm | □ |
| 300mm | 290-310mm | ______ mm | □ |
| 500mm | 490-510mm | ______ mm | □ |
| 1000mm | 990-1010mm | ______ mm | □ |

### 5.4 Timeout Test

```
Procedure:
1. Place sensor with no target (open air)
2. Verify timeout (no echo within 30ms)
3. Verify: returns error or max range
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Timeout behavior | Error/max range | ______ | □ |
| No crash | Stable | ______ | □ |

### 5.5 Power Consumption

```
Procedure:
1. Measure current with sensor active
2. Measure current with sensor on VEXT (off)
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Active current | 5-10 mA | ______ mA | □ |
| VEXT off current | 0 mA | ______ mA | □ |

### Stage 5 Completion Checklist

- [ ] JSN-SR04T powered from VEXT
- [ ] Distance measurements accurate
- [ ] Range test passed
- [ ] Timeout handling works
- [ ] Power consumption within spec

---

## Stage 6 — LoRa Validation (E22-400T22S)

**Objective:** Verify EBYTE E22-400T22S LoRa module.

### 6.1 Power and Connection

```
Procedure:
1. Connect E22-400T22S to 3.3V (always-on rail)
2. Connect TXD → GPIO 10 (UART1 RX)
3. Connect RXD → GPIO 9 (UART1 TX)
4. Connect AUX → GPIO 4
5. Connect M0 → GPIO 27
6. Connect M1 → GPIO 26
7. **CONNECT 433 MHz ANTENNA FIRST!**
8. Power on ESP32
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| E22 VCC | 3.3V | ______ V | □ |
| E22 AUX (idle) | LOW | ______ V | □ |
| E22 M0 (idle) | LOW | ______ V | □ |
| E22 M1 (idle) | LOW | ______ V | □ |

### 6.2 AT Command Test

```
Procedure:
1. Set M0=HIGH, M1=HIGH (configuration mode)
2. Send "AT" command
3. Expect "OK" response
4. Send "AT+VERSION"
5. Expect version string
6. Reset to normal mode (M0=LOW, M1=LOW)
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| AT command response | "OK" | ______ | □ |
| Version response | Version string | ______ | □ |
| No timeout | < 1s response | ______ | □ |

### 6.3 Configuration Test

```
Procedure:
1. Enter configuration mode
2. Set address: AT+ADDRESS=1
3. Set frequency: AT+BAND=433000
4. Set air rate: AT+PARAMETER=12,0,1
5. Set TX power: AT+POWER=22
6. Read back configuration
7. Reset to normal mode
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Address set | 1 | ______ | □ |
| Frequency set | 433000 | ______ | □ |
| Parameters set | 12,0,1 | ______ | □ |
| TX power set | 22 | ______ | □ |

### 6.4 Transparent Transmission Test (Two Nodes)

```
Procedure:
1. Set up Node A (address=1) and Node B (address=2)
2. Both on same frequency (433.0 MHz)
3. Node A sends "HELLO" to Node B
4. Node B receives "HELLO"
5. Node B sends "WORLD" to Node A
6. Node A receives "WORLD"
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Node A → B | "HELLO" received | ______ | □ |
| Node B → A | "WORLD" received | ______ | □ |
| No data corruption | Exact match | ______ | □ |
| Latency | < 500ms | ______ ms | □ |

### 6.5 RSSI Test (If Supported)

```
Procedure:
1. Enable RSSI reporting (AT command)
2. Measure RSSI at 1m distance
3. Measure RSSI at 10m distance
4. Verify RSSI decreases with distance
```

| Distance | Expected RSSI | Actual RSSI | Pass/Fail |
|---|---|---|---|
| 1m | -30 to -50 dBm | ______ dBm | □ |
| 10m | -60 to -80 dBm | ______ dBm | □ |

### 6.6 Power Consumption

```
Procedure:
1. Measure current during TX
2. Measure current during RX
3. Measure current in sleep mode
```

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| TX current | 100-120 mA | ______ mA | □ |
| RX current | 5-10 mA | ______ mA | □ |
| Sleep current | 1-2 µA | ______ µA | □ |

### Stage 6 Completion Checklist

- [ ] AT commands work
- [ ] Configuration set successfully
- [ ] Transparent transmission works (both directions)
- [ ] RSSI values reasonable (if supported)
- [ ] Power consumption within spec
- [ ] **Antenna connected before power-on**

---

## Stage 7 — Integrated System Validation

**Objective:** Verify complete system operation.

### 7.1 Full Boot Sequence

```
Procedure:
1. Power on ESP32 with all peripherals connected
2. Verify boot sequence:
   - Serial banner prints
   - ConfigManager loads from NVS
   - BMP280 initialized
   - MPU6050 initialized
   - E22 configured
   - FADCR router initialized
   - Mesh security configured
3. Verify no crashes or resets
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Boot complete | All modules init | ______ | □ |
| No crashes | Stable | ______ | □ |
| Status command | Works | ______ | □ |

### 7.2 Telemetry Transmission

```
Procedure:
1. Configure node as non-gateway
2. Configure gateway node
3. Wait for telemetry cycle (5 minutes or reduced interval)
4. Verify telemetry received at gateway
5. Check payload fields:
   - waterLevelMm (from JSN-SR04T)
   - temperatureC (from BMP280)
   - humidityPct (= 0, BMP280 has none)
   - baroPa (from BMP280)
   - tiltDeg (from MPU6050)
   - batteryPct (from ADC)
   - faults (should be 0)
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Telemetry received | Yes | ______ | □ |
| Payload complete | All fields present | ______ | □ |
| Values reasonable | Within spec | ______ | □ |
| Faults = 0 | No faults | ______ | □ |

### 7.3 FADCR Routing

```
Procedure:
1. Set up 3-node chain: Node A → Node B → Node C (gateway)
2. Verify Node A's telemetry reaches Node C
3. Verify hop count = 2
4. Kill Node B (power off)
5. Verify Node A's telemetry still reaches Node C (via flood fallback)
6. Restore Node B
7. Verify route recovery
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Direct route | 1 hop | ______ | □ |
| Multi-hop route | 2 hops | ______ | □ |
| Failover works | Flood fallback | ______ | □ |
| Route recovery | Re-learns route | ______ | □ |

### 7.4 Deep Sleep Test

```
Procedure:
1. Configure short TX interval (30 seconds)
2. Observe sleep/wake cycle
3. Verify VEXT off during sleep
4. Verify current during sleep
5. Verify wake on timer
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| VEXT off in sleep | 0V | ______ V | □ |
| Sleep current | < 50 µA | ______ µA | □ |
| Wake on timer | Yes | ______ | □ |
| Cycle stable | No crashes | ______ | □ |

### 7.5 Alarm Mode Test

```
Procedure:
1. Set water level above threshold
2. Verify alarm mode activates
3. Verify TX interval decreases (30 seconds)
4. Verify telemetry received at faster rate
5. Set water level below threshold
6. Verify return to normal mode
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Alarm activates | Yes | ______ | □ |
| TX interval | 30 seconds | ______ s | □ |
| Normal mode returns | Yes | ______ | □ |

### 7.6 Power-Down Test

```
Procedure:
1. Disconnect solar panel
2. Drain battery (or simulate low voltage)
3. Verify low-battery behavior:
   - Battery < 20%: reduced sampling
   - Battery < 10%: no TX, sleep only
   - Battery < 5%: emergency sleep
4. Verify no crashes during transitions
```

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Low battery detected | Yes | ______ | □ |
| Behavior appropriate | Per thresholds | ______ | □ |
| No crashes | Stable | ______ | □ |

### Stage 7 Completion Checklist

- [ ] Full boot sequence successful
- [ ] Telemetry transmitted and received
- [ ] FADCR routing works (multi-hop)
- [ ] Deep sleep works (VEXT off, low current)
- [ ] Alarm mode works (faster TX)
- [ ] Power-down behavior correct
- [ ] **No crashes throughout all tests**

---

## Final Acceptance Checklist

| Stage | Status | Notes |
|---|---|---|
| Stage 0: Bench Setup | □ PASS | |
| Stage 1: ESP32 Validation | □ PASS | |
| Stage 2: BMP280 Validation | □ PASS | |
| Stage 3: MPU6050 Validation | □ PASS | |
| Stage 4: GPS Validation | □ PASS | (Optional) |
| Stage 5: JSN-SR04T Validation | □ PASS | |
| Stage 6: LoRa Validation | □ PASS | |
| Stage 7: Integrated Validation | □ PASS | |
| **OVERALL** | □ PASS | **READY FOR PROTOTYPE** |

---

## Common Issues and Solutions

| Issue | Likely Cause | Solution |
|---|---|---|
| ESP32 won't boot | GPIO 0/2/12 HIGH | Pull-down resistors |
| I2C devices not found | Missing pull-ups | Add 4.7kΩ to SDA/SCL |
| BMP280 at wrong address | SDO not connected to GND | Verify SDO pin |
| MPU6050 not detected | AD0 not connected to GND | Verify AD0 pin |
| JSN-SR04T no echo | VEXT off | Enable VEXT (GPIO 25) |
| E22 AT commands fail | Not in config mode | Set M0=HIGH, M1=HIGH |
| No LoRa reception | No antenna | **Connect antenna!** |
| Telemetry not received | Wrong frequency | Verify both nodes on same freq |
| Deep sleep current high | E22 not sleeping | Command E22 to sleep |
| GPS no fix | Cold start | Wait 2-5 minutes outdoors |

---

**END OF BRING-UP PROCEDURE**
