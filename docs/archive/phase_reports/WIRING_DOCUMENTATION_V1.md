# Wiring Documentation — Off-Grid Swarm V1 (Frozen Hardware)

**Date:** 2026-08-19
**Hardware Freeze Version:** V1.0
**Target:** ESP32-WROOM-32 + EBYTE E22-400T22S + Sensors

---

## 1. Breadboard Wiring Diagram (Top View)

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                            BREADBOARD LAYOUT                                     │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  +3.3V Rail ──────────────────────────────────────────────────────────────────  │
│  GND Rail   ──────────────────────────────────────────────────────────────────  │
│                                                                                 │
│  ┌─────────────────────┐                                                        │
│  │   ESP32-WROOM-32    │                                                        │
│  │   Development Board │                                                        │
│  │                     │                                                        │
│  │  3V3 ───────────────┼──── +3.3V Rail                                         │
│  │  GND ───────────────┼──── GND Rail                                           │
│  │  VIN ───────────────┼──── VEXT (from Li-ion via LDO)                         │
│  │                     │                                                        │
│  │  GPIO 2 ────────────┼──── 330Ω ──── LED Anode ──── LED Cathode ──── GND     │
│  │  GPIO 4 ────────────┼──── E22 AUX                                            │
│  │  GPIO 5 ────────────┼──── JSN-SR04T TRIG                                     │
│  │  GPIO 13 ───────────┼──── E22 RXD                                            │
│  │  GPIO 14 ───────────┼──── E22 TXD                                            │
│  │  GPIO 16 ───────────┼──── GPS TX                                             │
│  │  GPIO 17 ───────────┼──── GPS RX                                             │
│  │  GPIO 18 ───────────┼──── JSN-SR04T ECHO                                     │
│  │  GPIO 21 ───────────┼──── I2C SDA (with 4.7kΩ pull-up to 3.3V)              │
│  │  GPIO 22 ───────────┼──── I2C SCL (with 4.7kΩ pull-up to 3.3V)              │
│  │  GPIO 25 ───────────┼──── VEXT Control (to N-MOSFET Gate)                    │
│  │  GPIO 26 ───────────┼──── E22 M1                                             │
│  │  GPIO 27 ───────────┼──── E22 M0                                             │
│  │  GPIO 16 ───────────┼──── GPS TX (UART2 RX)                                  │
│  │  GPIO 36 ───────────┼──── 100kΩ ──── VBAT (battery divider center)          │
│  │  GPIO 39 ───────────┼──── 200kΩ ──── VSOLAR (solar divider center)          │
│  │                     │                                                        │
│  └─────────────────────┘                                                        │
│                                                                                 │
└─────────────────────────────────────────────────────────────────────────────────┘
```

---

## 2. Sensor Connection Diagrams

### 2.1 BMP280 (I2C)

```
┌──────────────────┐
│    BMP280        │
│    breakout      │
├──────────────────┤
│ VCC  ────────────┼──── +3.3V Rail
│ GND  ────────────┼──── GND Rail
│ SDA  ────────────┼──── GPIO 21 (ESP32)  +  4.7kΩ pull-up to 3.3V
│ SCL  ────────────┼──── GPIO 22 (ESP32)  +  4.7kΩ pull-up to 3.3V
│ SDO  ────────────┼──── GND (sets I2C address to 0x76)
│ CSB  ────────────┼──── 3.3V (selects I2C mode)
└──────────────────┘

I2C Address: 0x76 (SDO → GND)
```

### 2.2 MPU6050 (I2C, shared bus with BMP280)

```
┌──────────────────┐
│    MPU6050       │
│    breakout      │
├──────────────────┤
│ VCC  ────────────┼──── +3.3V Rail (via VEXT for sleep control)
│ GND  ────────────┼──── GND Rail
│ SDA  ────────────┼──── GPIO 21 (shared with BMP280)
│ SCL  ────────────┼──── GPIO 22 (shared with BMP280)
│ AD0  ────────────┼──── GND (sets I2C address to 0x68)
│ INT  ────────────┼──── (optional, not used)
└──────────────────┘

I2C Address: 0x68 (AD0 → GND)
Bus: Shared with BMP280 (no address conflict)
```

### 2.3 JSN-SR04T (Ultrasonic)

```
┌──────────────────┐
│   JSN-SR04T-2.0  │
│   Waterproof     │
├──────────────────┤
│ VCC  ────────────┼──── VEXT (3.3V switched, OFF in sleep)
│ GND  ────────────┼──── GND Rail
│ TRIG ────────────┼──── GPIO 5 (ESP32)
│ ECHO ────────────┼──── GPIO 18 (ESP32)
└──────────────────┘

Operation: 3.3V (VEXT switched)
Trigger: 10µs HIGH pulse on TRIG
Echo: Pulse width = distance × 58µs (for cm)
```

### 2.4 u-blox Neo-6M (GPS, optional V1)

```
┌──────────────────┐
│   u-blox Neo-6M  │
│   GPS Module     │
├──────────────────┤
│ VCC  ────────────┼──── VEXT (3.3V switched, OFF in sleep)
│ GND  ────────────┼──── GND Rail
│ TX   ────────────┼──── GPIO 16 (ESP32 UART2 RX)
│ RX   ────────────┼──── GPIO 17 (ESP32 UART2 TX, optional)
│ PPS  ────────────┼──── (optional, not used)
└──────────────────┘

Operation: 3.3V, 9600 baud UART
NMEA output: GPGGA, GPRMC sentences
Note: GPS is optional for V1 — leave unconnected if not fitted
```

---

## 3. LoRa Connection Diagram (E22-400T22S)

```
┌──────────────────┐                    ┌──────────────────┐
│   ESP32-WROOM-32 │                    │ EBYTE E22-400T22S│
│                  │                    │ 433 MHz LoRa     │
├──────────────────┤                    ├──────────────────┤
│                  │                    │                  │
│ GPIO 9  (TX1) ──┼────────────────────┼ RXD              │
│ GPIO 10 (RX1) ──┼────────────────────┼ TXD              │
│ GPIO 4         ──┼────────────────────┼ AUX              │
│ GPIO 26        ──┼────────────────────┼ M1               │
│ GPIO 27        ──┼────────────────────┼ M0               │
│                  │                    │                  │
│ 3V3             ──┼────────────────────┼ VCC              │
│ GND             ──┼────────────────────┼ GND              │
│                  │                    │                  │
│                  │                    │ SMA ──── 433 MHz │
│                  │                    │        Antenna   │
└──────────────────┘                    └──────────────────┘

UART Config: 9600 baud, 8N1
Default Mode: M0=LOW, M1=LOW (Normal/Transparent)
```

### 3.1 E22-400T22S Mode Control Truth Table

| M1 (GPIO26) | M0 (GPIO27) | Mode | AT Commands | Description |
|---|---|---|---|---|
| LOW | LOW | Normal | No | Transparent UART ↔ LoRa |
| LOW | HIGH | Wake-up | No | Adds preamble for receiver |
| HIGH | LOW | Power-save | No | WOR (wake on radio) |
| HIGH | HIGH | Configuration | Yes | AT command mode |

**Boot default:** M0=LOW, M1=LOW (Normal mode)
**Configuration:** Set M0=HIGH, M1=HIGH, send AT commands, then reset to Normal mode

---

## 4. Power Connection Diagram

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                           POWER ARCHITECTURE                                 │
├─────────────────────────────────────────────────────────────────────────────┤
│                                                                             │
│  ┌──────────────┐      ┌──────────────┐      ┌──────────────────────────┐  │
│  │ 5W 6V Solar  │─────▶│ SS14 Schottky│─────▶│ CN3065 Li-ion Charger    │  │
│  │ Panel        │      │ Diode        │      │ (VIN+, VIN−)            │  │
│  │              │      │ (Anode→Panel)│      │ (BAT+, BAT−)            │  │
│  └──────────────┘      └──────────────┘      └───────────┬──────────────┘  │
│                                                          │                 │
│                                    ┌─────────────────────┘                 │
│                                    │                                       │
│                    ┌───────────────▼───────────────┐                       │
│                    │ Samsung INR18650-30Q          │                       │
│                    │ 3000mAh Li-ion (3.7V)         │                       │
│                    │ + DW01A/FS8205A Protection     │                       │
│                    │ (Over-discharge: 2.5V)         │                       │
│                    │ (Overcurrent: 3A)              │                       │
│                    └───────────────┬───────────────┘                       │
│                                    │                                       │
│                    ┌───────────────┼───────────────┐                       │
│                    │               │               │                       │
│              ┌─────▼─────┐  ┌─────▼─────┐  ┌─────▼─────┐                 │
│              │ 1A Poly-  │  │ 100kΩ     │  │ 200kΩ     │                 │
│              │ fuse      │  │ /100kΩ    │  │ /100kΩ    │                 │
│              │           │  │ Divider   │  │ Divider   │                 │
│              └─────┬─────┘  │ (→GPIO36) │  │ (→GPIO39) │                 │
│                    │        └───────────┘  └───────────┘                 │
│              ┌─────▼─────┐                                              │
│              │ AMS1117   │                                              │
│              │ 3.3V LDO  │                                              │
│              │ (VIN→VBAT)│                                              │
│              │ (VOUT→3V3)│                                              │
│              └─────┬─────┘                                              │
│                    │                                                     │
│         ┌──────────┼──────────┐                                          │
│         │          │          │                                          │
│    ┌────▼────┐ ┌───▼────┐ ┌──▼───────────────┐                         │
│    │ ESP32   │ │ E22    │ │ VEXT Switch      │                         │
│    │ WROOM-32│ │ LoRa   │ │ (GPIO25→N-MOS)   │                         │
│    │ 3.3V    │ │ 3.3V   │ │ → BMP280         │                         │
│    └─────────┘ └────────┘ │ → MPU6050        │                         │
│                           │ → JSN-SR04T      │                         │
│                           │ → Neo-6M GPS     │                         │
│                           └──────────────────┘                         │
│                                                                       │
└─────────────────────────────────────────────────────────────────────┘
```

---

## 5. ADC Voltage Divider Details

### 5.1 Battery Voltage Divider (GPIO 36)

```
VBAT (3.0-4.2V) ──── 100kΩ ──┬── 100kΩ ──── GND
                               │
                            GPIO 36
                          (ADC1_CH0)

FSR = VBAT × (100k / (100k + 100k)) × 2 = VBAT × 1.0
ADC Range: 0 - 3.3V (maps to 0 - 4.2V battery)
```

**Calibration points:**
- 4.2V battery → 4.2V at ADC (1:1 divider, FSR=4.2V)
- 3.7V nominal → 3.7V at ADC
- 3.0V cutoff → 3.0V at ADC

### 5.2 Solar Voltage Divider (GPIO 39)

```
VSOLAR (0-6V) ──── 200kΩ ──┬── 100kΩ ──── GND
                              │
                           GPIO 39
                         (ADC1_CH3)

FSR = VSOLAR × (100k / (200k + 100k)) × 3 = VSOLAR × 0.5 × 3 = VSOLAR × 1.5
ADC Range: 0 - 3.3V (maps to 0 - 9.9V solar)
```

---

## 6. I2C Bus Wiring (Shared BMP280 + MPU6050)

```
                    ┌─────────────┐
                    │ ESP32       │
                    │ GPIO 21 ────┼──────┬──────┬────── 4.7kΩ ──── 3.3V
                    │ GPIO 22 ────┼──────┼──────┼────── 4.7kΩ ──── 3.3V
                    └─────────────┘      │      │
                                         │      │
                                    ┌────▼───┐ ┌▼──────┐
                                    │BMP280  │ │MPU6050│
                                    │0x76    │ │0x68   │
                                    │SCL──┬──│─│─SCL──┬│
                                    │SDA──┼──│─│─SDA──┼│
                                    │GND──┼──│─│─GND──┼│
                                    │VCC──┼──│─│─VCC──┼│
                                    └─────┼──│─│──────┼│
                                          │  │ │      │ │
                                    GND ──┘  │ │      │ │ VEXT
                                    3.3V ────┘ │      │ │ (switched)
                                          GND ─┘      │ │
                                          3.3V ───────┘ │
                                                        │
                                              VEXT ─────┘
```

---

## 7. VEXT Control Circuit

```
ESP32 GPIO 25 ──────── 10kΩ ──┬── N-MOSFET Gate (2N7002 or similar)
                               │
                              GND
                               │
                          ┌────▼────┐
                          │N-MOSFET │
                          │ Drain ──┼──── VEXT_RAIL (3.3V to sensors)
                          │ Source ─┼──── GND
                          │ Gate ───┼──── (from GPIO 25 via 10kΩ)
                          └─────────┘

Operation:
  GPIO 25 HIGH → MOSFET ON → VEXT_RAIL = 3.3V → Sensors powered
  GPIO 25 LOW  → MOSFET OFF → VEXT_RAIL = 0V → Sensors unpowered
```

---

## 8. Status LED Circuit

```
ESP32 GPIO 2 ──────── 330Ω ──────── LED Anode (+) ──────── LED Cathode (−) ──────── GND

Current: (3.3V - 2.0V) / 330Ω ≈ 3.9mA (safe for LED and GPIO)
```

---

## 9. Breadboard Power Rails

```
┌─────────────────────────────────────────────────────────────┐
│                    BREADBOARD POWER RAILS                     │
├─────────────────────────────────────────────────────────────┤
│                                                               │
│  +3.3V Rail (from AMS1117 LDO output):                       │
│  ├── ESP32 3V3 pin                                            │
│  ├── E22 VCC                                                  │
│  ├── BMP280 VCC                                               │
│  ├── I2C pull-ups (4.7kΩ × 2)                                │
│  └── (NOT MPU6050 — on VEXT for sleep control)               │
│                                                               │
│  GND Rail (common ground):                                    │
│  ├── ESP32 GND                                                │
│  ├── E22 GND                                                  │
│  ├── BMP280 GND                                               │
│  ├── All dividers                                             │
│  └── All other GNDs                                           │
│                                                               │
│  VEXT Rail (from N-MOSFET drain, 3.3V switched):             │
│  ├── MPU6050 VCC (via VEXT for sleep control)                 │
│  ├── JSN-SR04T VCC                                            │
│  ├── Neo-6M GPS VCC                                           │
│  └── (BMP280 stays on 3.3V always-on for baro reference)     │
│                                                               │
│  VBAT Rail (direct from battery, 3.0-4.2V):                  │
│  ├── AMS1117 VIN                                              │
│  ├── CN3065 BAT+                                              │
│  └── 100kΩ/100kΩ divider (→ GPIO 36)                         │
│                                                               │
└─────────────────────────────────────────────────────────────┘
```

---

## 10. Wire Color Coding (Recommended)

| Function | Color | Example |
|---|---|---|
| Power (3.3V) | Red | VCC rails, LDO output |
| Ground | Black | All GND connections |
| I2C SDA | Blue | GPIO 21 → BMP280/MPU6050 |
| I2C SCL | Yellow | GPIO 22 → BMP280/MPU6050 |
| UART TX | Green | GPIO 13 → E22 RXD |
| UART RX | Orange | GPIO 14 → E22 TXD |
| GPIO (general) | White | TRIG, ECHO, AUX, M0, M1 |
| VEXT (switched) | Purple | Sensor power rail |
| Battery ADC | Brown | 100k/100k divider center |
| Solar ADC | Gray | 200k/100k divider center |

---

## 11. Pre-Power Checklist

Before connecting power, verify:

### 11.1 Power Rails

- [ ] **AMS1117 orientation correct** (tab = GND, VOUT = right, VIN = left)
- [ ] **SS14 diode orientation correct** (band = cathode toward CN3065)
- [ ] **Polyfuse in series** (between battery and LDO)
- [ ] **No short circuits** between 3.3V and GND
- [ ] **Battery polarity correct** (do NOT reverse Li-ion cell!)

### 11.2 Signal Connections

- [ ] **GPIO 6/7/8/11 NOT connected** (SPI Flash — will crash ESP32)
- [ ] **GPIO 0, 2, 12 LOW at boot** (strapping pins for normal mode)
- [ ] **I2C pull-ups present** (4.7kΩ on SDA/SCL)
- [ ] **E22 M0/M1 LOW at boot** (normal/transparent mode)
- [ ] **JSN-SR04T on VEXT** (not always-on 3.3V rail)
- [ ] **GPS on VEXT** (not always-on 3.3V rail)
- [ ] **E22 AUX to GPIO 4** (for status/interrupt)

### 11.3 ADC Connections

- [ ] **Battery divider: 100k/100k** (1:1 ratio)
- [ ] **Solar divider: 200k/100k** (2:1 ratio)
- [ ] **Divider centers to correct GPIO** (36 for battery, 39 for solar)
- [ ] **Divider GNDs connected to common ground**

---

## 12. Common Wiring Mistakes (Avoid)

| Mistake | Consequence | Prevention |
|---|---|---|
| Connecting to GPIO 6/7/8/11 | ESP32 crashes / boot failure | Never use these pins |
| GPIO 0/2/12 HIGH at boot | Boot into download mode | Pull-down resistors |
| Missing I2C pull-ups | I2C devices not detected | Always add 4.7kΩ |
| E22 M0/M1 HIGH at boot | AT command mode (no data) | Pull-down for normal mode |
| MPU6050 on always-on rail | 3.9mA always (no sleep savings) | Put on VEXT rail |
| BMP280 on VEXT rail | No baro reference in sleep | Keep on always-on 3.3V |
| Wrong battery divider ratio | Incorrect voltage reading | Measure before trusting |
| Reverse battery polarity | Destroy ESP32 + components | Mark polarity clearly |

---

## 13. Breadboard Layout Tips

### 13.1 Component Placement

```
┌─────────────────────────────────────────────────────────────┐
│                    BREADBOARD LAYOUT TIPS                     │
├─────────────────────────────────────────────────────────────┤
│                                                               │
│  1. Place ESP32-WROOM-32 DevKit across the center channel    │
│  2. Place E22-400T22S near GPIO 13/14 (short UART wires)    │
│  3. Place BMP280 and MPU6050 on opposite sides of I2C bus    │
│  4. Place JSN-SR04T connector near GPIO 5/18                 │
│  5. Place voltage dividers near GPIO 36/39 (short ADC wires) │
│  6. Keep power rails uncluttered (use jumpers, not long wire)│
│  7. Keep I2C wires short (<10cm) to avoid capacitance issues │
│  8. Use solid-core wire for breadboard (not stranded)         │
│                                                               │
└─────────────────────────────────────────────────────────────┘
```

### 13.2 Power Rail Usage

```
Breadboard Power Rails:
  [+3.3V] ← AMS1117 LDO output
  [GND]   ← Common ground
  [VBAT]  ← Direct from battery (for ADC dividers)
  [VEXT]  ← From N-MOSFET (for sensors)

Use all 4 rails to avoid crossing wires over components.
```

---

## 14. Testing Points

| Test Point | Location | Expected Value | Measurement |
|---|---|---|---|
| TP1: VBAT | Battery + terminal | 3.0–4.2V | Multimeter |
| TP2: V3V3 | AMS1117 VOUT | 3.3V ± 0.1V | Multimeter |
| TP3: VEXT | N-MOSFET drain | 3.3V when GPIO25 HIGH | Multimeter |
| TP4: I2C SDA | GPIO 21 | 3.3V idle (pulled up) | Oscilloscope |
| TP5: I2C SCL | GPIO 22 | 3.3V idle (pulled up) | Oscilloscope |
| TP6: E22 TXD | E22 pin TXD | 3.3V idle | Oscilloscope |
| TP7: E22 AUX | E22 pin AUX | LOW = idle, HIGH = busy | Multimeter |
| TP8: Battery ADC | GPIO 36 | 0–3.3V (scaled battery) | Multimeter |

---

**END OF WIRING DOCUMENTATION**
