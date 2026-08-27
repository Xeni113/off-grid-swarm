# V1 Prototype Assembly Package

**Date:** 2026-08-19
**Hardware Freeze:** V1.0 — FINAL
**Purpose:** Step-by-step prototype assembly and bring-up guide

---

## 1. Bench Wiring — Assembly Order

### 1.1 Required Equipment

| Item | Purpose |
|---|---|
| Solderless breadboard | Platform |
| ESP32-WROOM-32 DevKit | MCU |
| E22-400T22S | LoRa radio |
| BMP280 breakout | Barometer |
| MPU6050 breakout (GY-521) | IMU |
| JSN-SR04T | Water level sensor |
| Neo-6M GPS (optional) | GPS module |
| Jumper wires (M-M, M-F) | Connections |
| USB cable | Programming |
| Bench power supply (3.3V) | Initial power-on |
| Multimeter | Verification |
| 433 MHz antenna | **BEFORE power-on** |

### 1.2 Assembly Sequence

**Step 1: Place ESP32 on breadboard**
- ESP32 straddles center channel
- Ensure GPIO 0 has pull-up (10kΩ to 3.3V), GPIO 12 has pull-down (10kΩ to GND)

**Step 2: Power rails**
- Connect ESP32 3V3 → breadboard +3.3V rail
- Connect ESP32 GND → breadboard GND rail
- Verify: 3.3V at rail with multimeter

**Step 3: Boot strap pull-downs**
- GPIO 0 → 10kΩ → GND
- GPIO 2 → 330Ω → LED → GND (status LED)
- GPIO 12 → 10kΩ → GND

**Step 4: I2C bus**
- GPIO 21 → breadboard SDA rail
- GPIO 22 → breadboard SCL rail
- SDA → 4.7kΩ → 3.3V
- SCL → 4.7kΩ → 3.3V

**Step 5: BMP280**
- VCC → VEXT rail (start with 3.3V for testing)
- GND → GND
- SDA → SDA rail
- SCL → SCL rail
- SDO → GND (address 0x76)
- CSB → 3.3V (I2C mode)

**Step 6: MPU6050**
- VCC → VEXT rail
- GND → GND
- SDA → SDA rail
- SCL → SCL rail
- AD0 → GND (address 0x68)

**Step 7: E22-400T22S**
- VCC → 3.3V rail (always-on)
- GND → GND
- TXD → GPIO 10 (UART1 RX)
- RXD → GPIO 9 (UART1 TX)
- AUX → GPIO 4 (with 10kΩ pull-up to 3.3V)
- M0 → GPIO 27 (with 10kΩ pull-down to GND)
- M1 → GPIO 26 (with 10kΩ pull-down to GND)
- **CONNECT 433 MHz ANTENNA NOW**

**Step 8: JSN-SR04T**
- VCC → VEXT rail
- GND → GND
- TRIG → GPIO 5
- ECHO → GPIO 18

**Step 9: GPS (optional)**
- VCC → VEXT rail
- GND → GND
- TX → GPIO 34
- RX → GPIO 17

**Step 10: VEXT control**
- GPIO 25 → N-MOSFET gate
- N-MOSFET drain → VEXT rail
- N-MOSFET source → GND
- VEXT rail → BMP280 VCC, MPU6050 VCC, JSN VCC, GPS VCC

**Step 11: ADC dividers**
- Battery: 100kΩ/100kΩ from VBAT to GND, center to GPIO 36
- Solar: 200kΩ/100kΩ from VSOLAR to GND, center to GPIO 39

---

## 2. Bring-Up Sequence

### 2.1 Stage 0: Pre-Power Checks

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| No shorts between 3.3V and GND | >10kΩ | ______ | □ |
| I2C pull-ups present | ~4.7kΩ | ______ | □ |
| E22 antenna connected | Yes | ______ | □ |
| GPIO 0, 2, 12 LOW | Yes | ______ | □ |

### 2.2 Stage 1: ESP32 Boot

**Action:** Connect USB, open serial monitor (115200 baud), press reset.

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Boot messages appear | Yes | ______ | □ |
| No garbage characters | Clean ASCII | ______ | □ |
| ESP32 chip ID visible | Yes | ______ | □ |

**Failure:** No output → check USB cable, verify CP2102/CH340 driver installed.

### 2.3 Stage 2: I2C Scan

**Action:** Upload I2C scanner sketch, check for devices.

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| BMP280 detected | 0x76 | ______ | □ |
| MPU6050 detected | 0x68 | ______ | □ |

**Failure:** No devices → check pull-ups, verify SDO/AD0 pins, check VEXT power.

### 2.4 Stage 3: BMP280 Read

**Action:** Initialize BMP280, read temperature and pressure.

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Temperature | 20–30°C | ______ °C | □ |
| Pressure | 950–1050 hPa | ______ hPa | □ |
| Humidity | 0 (BMP280 has none) | ______ | □ |

### 2.5 Stage 4: MPU6050 Read

**Action:** Initialize MPU6050, read accelerometer.

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Z accel (flat) | 9.6–10.0 m/s² | ______ | □ |
| X/Y accel (flat) | ±0.2 m/s² | ______ | □ |

### 2.6 Stage 5: JSN-SR04T Read

**Action:** Trigger measurement, read echo.

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Distance 500mm | 490–510mm | ______ mm | □ |
| Timeout (open air) | Error/max range | ______ | □ |

### 2.7 Stage 6: E22 LoRa Test

**Action:** Enter config mode, send AT command, verify response.

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| AT → OK | Yes | ______ | □ |
| Set frequency 433.0 | Success | ______ | □ |
| Set TX power 22 | Success | ______ | □ |
| Transparent TX (2 nodes) | Data received | ______ | □ |

**Failure:** No AT response → check M0/M1 pins (must be HIGH for config mode), verify UART wiring.

### 2.8 Stage 7: GPS Test (Optional)

**Action:** Enable VEXT, wait for NMEA sentences.

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| NMEA sentences | $GPGGA, $GPRMC | ______ | □ |
| Fix acquired | ≥4 satellites | ______ | □ |
| Cold start time | 2–5 min | ______ min | □ |

### 2.9 Stage 8: Full System Test

**Action:** Run complete telemetry cycle.

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Boot complete | All modules init | ______ | □ |
| Sensors read | Values reasonable | ______ | □ |
| Packet built | Valid JSON | ______ | □ |
| Packet transmitted | Gateway receives | ______ | □ |
| Deep sleep | VEXT OFF, current drops | ______ | □ |

---

## 3. Failure Diagnosis

| Symptom | Likely Cause | Fix |
|---|---|---|
| ESP32 won't boot | GPIO 0 LOW (download mode) | Verify GPIO 0 pull-up to 3.3V |
| No serial output | Wrong USB port or driver | Check Device Manager |
| I2C devices not found | Missing pull-ups | Add 4.7kΩ resistors |
| BMP280 wrong address | SDO not to GND | Connect SDO → GND |
| MPU6050 not detected | AD0 not to GND | Connect AD0 → GND |
| E22 AT fail | Not in config mode | Set M0=HIGH, M1=HIGH |
| No LoRa reception | No antenna | **Connect antenna!** |
| JSN no echo | VEXT off | Enable VEXT (GPIO 25) |
| GPS no fix | Cold start | Wait 2–5 min outdoors |
| Deep sleep current high | E22 not sleeping | Command E22 to sleep |

---

## 4. Prototype Validation Checklist

### 4.1 Power Validation

| Item | Status |
|---|---|
| Battery voltage reading correct (±0.1V) | □ |
| V3V3 rail = 3.3V ±0.1V | □ |
| VEXT switches on/off with GPIO 25 | □ |
| Deep sleep current <50µA (target) | □ |
| Solar charging works (CN3065) | □ |

### 4.2 Sensor Validation

| Item | Status |
|---|---|
| BMP280 detected at 0x76 | □ |
| BMP280 temperature reasonable | □ |
| BMP280 pressure reasonable | □ |
| MPU6050 detected at 0x68 | □ |
| MPU6050 accelerometer accurate | □ |
| JSN-SR04T distance accurate | □ |

### 4.3 Communication Validation

| Item | Status |
|---|---|
| E22 AT commands work | □ |
| E22 transparent TX works | □ |
| E22 transparent RX works | □ |
| GPS NMEA received (optional) | □ |

### 4.4 System Validation

| Item | Status |
|---|---|
| Full boot sequence successful | □ |
| Telemetry transmitted | □ |
| Deep sleep works | □ |
| Wake on timer works | □ |
| No crashes in 24h | □ |

---

**END OF PROTOTYPE ASSEMBLY PACKAGE**
