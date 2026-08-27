# V1 Schematic Capture Package

**Date:** 2026-08-19
**Hardware Freeze:** V1.0 — FINAL
**Purpose:** Single source of truth for schematic capture

> **This document and `docs/PIN_ASSIGNMENT_VALIDATION.md` are the ONLY approved references for schematic capture.**

---

## 1. System Architecture

### 1.1 System Block Diagram

```
┌─────────────────────────────────────────────────────────────────────────┐
│                    V1 SYSTEM ARCHITECTURE                                │
├─────────────────────────────────────────────────────────────────────────┤
│                                                                         │
│  ┌──────────────┐    ┌──────────────┐    ┌──────────────────────────┐  │
│  │ 5W 6V Solar  │───▶│ SS14 Schottky│───▶│ CN3065 Li-ion Solar      │  │
│  │ Panel        │    │ Diode        │    │ Charging Module           │  │
│  │ 5.5V Vmp     │    │ ~0.3V drop   │    │ 4.2V CV termination      │  │
│  │ 0.91A Imp    │    │              │    │ PROG-set charge current   │  │
│  └──────────────┘    └──────────────┘    └──────────┬───────────────┘  │
│                                                     │                  │
│                                    ┌────────────────▼───────────────┐  │
│                                    │ Samsung INR18650-30Q           │  │
│                                    │ 3000mAh Li-ion (3.7V nom)      │  │
│                                    │ 4.2V full, 3.0V cutoff         │  │
│                                    │ + DW01A/FS8205A Protection     │  │
│                                    │ (2.5V over-discharge cutoff)   │  │
│                                    └────────────────┬───────────────┘  │
│                                                     │                  │
│                              ┌───────────────────────┤                  │
│                              │                       │                  │
│                    ┌─────────▼──────────┐   ┌───────▼───────────────┐  │
│                    │ AMS1117-3.3V LDO   │   │ N-MOSFET VEXT Switch  │  │
│                    │ 5mA quiescent      │   │ GPIO 25 → Gate        │  │
│                    │ 1.1V dropout        │   │ HIGH = ON, LOW = OFF  │  │
│                    └─────────┬──────────┘   └───────┬───────────────┘  │
│                              │                       │                  │
│         ┌────────────────────┼───────────────────────┤                  │
│         │                    │                       │                  │
│  ┌──────▼──────┐  ┌─────────▼────────┐  ┌──────────▼──────────────┐  │
│  │ESP32-WROOM-32│  │ EBYTE E22-400T22S│  │ VEXT Rail (3.3V switched)│  │
│  │ (always-on)  │  │ LoRa Radio       │  │                          │  │
│  │              │  │ (always-on)      │  │ ├─ BMP280 (I2C, 0x76)    │  │
│  │ GPIO 21 (SDA)│◄┼──────────────────┤  │ ├─ MPU6050 (I2C, 0x68)   │  │
│  │ GPIO 22 (SCL)│◄┼──────────────────┤  │ ├─ JSN-SR04T (GPIO)      │  │
│  │ GPIO 9 (TX1) │──┼──────────────────┤  │ └─ Neo-6M GPS (UART)     │  │
│  │ GPIO 10 (RX1)│◄─┼──────────────────┤  └─────────────────────────┘  │
│  │ GPIO 4 (AUX) │◄─┼──────────────────┤                               │
│  │ GPIO 26 (M1) │──┼──────────────────┤                               │
│  │ GPIO 27 (M0) │──┼──────────────────┤                               │
│  │ GPIO 16 (RX2)│◄─┼──────────────────┤                               │
│  │ GPIO 17 (TX2)│──┼──────────────────┤                               │
│  │ GPIO 5 (TRIG)│──┼──────────────────┤                               │
│  │ GPIO 18(ECHO)│◄─┼──────────────────┤                               │
│  │ GPIO 25 (VEXT)│──┼──────────────────┤                               │
│  │ GPIO 2 (LED) │──┼──────────────────┤                               │
│  │ GPIO 36 (BAT)│◄─┼── ADC divider    │                               │
│  │ GPIO 39 (SOL)│◄─┼── ADC divider    │                               │
│  └──────────────┘  └──────────────────┘                               │
│                                                                         │
└─────────────────────────────────────────────────────────────────────────┘
```

### 1.2 Power Flow

```
Solar Panel (5W, 6V)
    │
    ▼
SS14 Schottky Diode (reverse blocking, ~0.3V drop)
    │
    ▼
CN3065 Charger (CC/CV, 4.2V termination for Li-ion)
    │
    ▼
Samsung INR18650-30Q (3000mAh, 3.7V nom, 4.2V full)
    │
    ├──▶ AMS1117-3.3V LDO (always-on → ESP32 + E22 + BMP280)
    │
    └──▶ N-MOSFET VEXT Switch (GPIO 25 → MPU6050, JSN-SR04T, GPS)
```

### 1.3 Data Flow

```
Sensors → TelemetryManager → PacketManager → MeshSecurity → FadcrRouter → LoRaManager → E22-400T22S → Radio
Radio → E22-400T22S → LoRaManager → PacketManager → MeshSecurity → FadcrRouter → TelemetryManager
```

---

## 2. Final Validated Pin Map

**Source:** `docs/PIN_ASSIGNMENT_VALIDATION.md` (validated 2026-08-19)

### 2.1 Complete Signal List

| Signal Name | ESP32 Pin | Direction | Voltage | Module | Boot State | Notes |
|---|---|---|---|---|---|---|
| **E22 LoRa** | | | | | | |
| E22_TXD | GPIO 13 | Output | 3.3V | E22-400T22S | — | UART1 TX (remapped from GPIO 9) |
| E22_RXD | GPIO 14 | Input | 3.3V | E22-400T22S | — | UART1 RX (remapped from GPIO 10) |
| E22_AUX | GPIO 4 | Input | 3.3V | E22-400T22S | Must be LOW* | *Add 10kΩ pull-up to 3.3V |
| E22_M0 | GPIO 27 | Output | 3.3V | E22-400T22S | — | LoRa mode bit 0 |
| E22_M1 | GPIO 26 | Output | 3.3V | E22-400T22S | — | LoRa mode bit 1 |
| E22_VCC | — | Power | 3.3V | E22-400T22S | — | Always-on rail |
| E22_GND | — | Ground | 0V | E22-400T22S | — | Common ground |
| **GPS Neo-6M** | | | | | | |
| GPS_TX | GPIO 16 | Input | 3.3V | Neo-6M | — | NMEA sentences (UART2 RX) |
| GPS_RX | GPIO 17 | Output | 3.3V | Neo-6M | — | Config commands (UART2 TX) |
| GPS_VCC | — | Power | 3.3V | Neo-6M | — | VEXT (switched) |
| GPS_GND | — | Ground | 0V | Neo-6M | — | Common ground |
| **BMP280** | | | | | | |
| BMP_SDA | GPIO 21 | Bidir | 3.3V | BMP280 | — | I2C data |
| BMP_SCL | GPIO 22 | Output | 3.3V | BMP280 | — | I2C clock |
| BMP_VCC | — | Power | 3.3V | BMP280 | — | VEXT (switched) |
| BMP_GND | — | Ground | 0V | BMP280 | — | Common ground |
| BMP_SDO | — | — | GND | BMP280 | — | Sets I2C address 0x76 |
| BMP_CSB | — | — | 3.3V | BMP280 | — | Selects I2C mode |
| **MPU6050** | | | | | | |
| MPU_SDA | GPIO 21 | Bidir | 3.3V | MPU6050 | — | Shared I2C bus |
| MPU_SCL | GPIO 22 | Output | 3.3V | MPU6050 | — | Shared I2C bus |
| MPU_VCC | — | Power | 3.3V | MPU6050 | — | VEXT (switched) |
| MPU_GND | — | Ground | 0V | MPU6050 | — | Common ground |
| MPU_AD0 | — | — | GND | MPU6050 | — | Sets I2C address 0x68 |
| MPU_INT | — | — | NC | MPU6050 | — | Not connected |
| **JSN-SR04T** | | | | | | |
| JSN_TRIG | GPIO 5 | Output | 3.3V | JSN-SR04T | Must be HIGH | 10µs trigger pulse |
| JSN_ECHO | GPIO 18 | Input | ≤3.3V | JSN-SR04T | — | Echo pulse width |
| JSN_VCC | — | Power | 3.3V | JSN-SR04T | — | VEXT (switched) |
| JSN_GND | — | Ground | 0V | JSN-SR04T | — | Common ground |
| **Power** | | | | | | |
| VBAT | GPIO 36 | ADC In | 0–3.3V | Divider | — | Battery voltage (1:1) |
| VSOLAR | GPIO 39 | ADC In | 0–3.3V | Divider | — | Solar voltage (2:1) |
| VEXT_CTRL | GPIO 25 | Output | 3.3V | N-MOSFET | — | HIGH = sensors ON |
| **LED** | | | | | | |
| LED_STATUS | GPIO 2 | Output | 3.3V | LED | Must be LOW | 330Ω series resistor |
| **USB Serial** | | | | | | |
| UART0_TX | GPIO 1 | Output | 3.3V | USB Bridge | — | Reserved for debug |
| UART0_RX | GPIO 3 | Input | 3.3V | USB Bridge | — | Reserved for debug |

---

## 3. GPIO Allocation Table

### 3.1 Final Allocation

| GPIO | Function | Status | Boot State | Notes |
|---|---|---|---|---|
| 0 | Strapping | **RESERVED** | Must be LOW | Boot mode select |
| 1 | UART0 TX | **RESERVED** | — | USB Serial debug |
| 2 | Status LED | **ASSIGNED** | Must be LOW | 330Ω to LED |
| 3 | UART0 RX | **RESERVED** | — | USB Serial debug |
| 4 | E22 AUX | **ASSIGNED** | **CAUTION** | Add 10kΩ pull-up |
| 5 | JSN TRIG | **ASSIGNED** | Must be HIGH | Internal pull-up |
| 6 | SPI Flash | **DO NOT USE** | — | Flash clock |
| 7 | SPI Flash | **DO NOT USE** | — | Flash data |
| 8 | SPI Flash | **DO NOT USE** | — | Flash data |
| 9 | UART1 TX | **ASSIGNED** | Must be HIGH | **CAUTION: SPI flash** |
| 10 | UART1 RX | **ASSIGNED** | Must be HIGH | **CAUTION: SPI flash** |
| 11 | SPI Flash | **DO NOT USE** | — | Flash CS |
| 12 | Strapping | **RESERVED** | Must be LOW | VDD_SDIO voltage |
| 13 | Free | **UNUSED** | — | Future expansion |
| 14 | Free | **UNUSED** | — | Future expansion |
| 15 | Free | **UNUSED** | — | Boot message control |
| 16 | UART2 RX | **ASSIGNED** | — | GPS TX (NMEA) |
| 17 | UART2 TX | **ASSIGNED** | — | GPS RX (config) |
| 18 | JSN ECHO | **ASSIGNED** | — | Echo pulse input |
| 19 | Free | **UNUSED** | — | VSPI MISO |
| 21 | I2C SDA | **ASSIGNED** | — | BMP280 + MPU6050 |
| 22 | I2C SCL | **ASSIGNED** | — | BMP280 + MPU6050 |
| 23 | Free | **UNUSED** | — | VSPI MOSI |
| 25 | VEXT CTRL | **ASSIGNED** | — | N-MOSFET gate |
| 26 | E22 M1 | **ASSIGNED** | — | LoRa mode |
| 27 | E22 M0 | **ASSIGNED** | — | LoRa mode |
| 32 | Free | **UNUSED** | — | ADC1, Touch |
| 33 | Free | **UNUSED** | — | ADC1, Touch |
| 34 | GPS TX | **ASSIGNED** | — | Input-only |
| 35 | Free | **UNUSED** | — | Input-only |
| 36 | Battery ADC | **ASSIGNED** | — | ADC1_CH0 |
| 39 | Solar ADC | **ASSIGNED** | — | ADC1_CH3 |

---

## 4. UART Architecture

### 4.1 UART Assignment

| UART | TX Pin | RX Pin | Purpose | Baud | Flow Control |
|---|---|---|---|---|---|
| UART0 | GPIO 1 | GPIO 3 | USB Serial (debug) | 115200 | None |
| UART1 | GPIO 13 | GPIO 14 | E22-400T22S LoRa | 9600 | AUX (GPIO 4) |
| UART2 | GPIO 17 | GPIO 16 | Neo-6M GPS | 9600 | None |

### 4.2 UART Details

**UART0 — USB Serial**
- Reserved for programming and debug
- Connected to CP2102/CH340 USB-UART bridge on DevKit
- Never reassign

**UART1 — E22 LoRa**
- Primary radio interface
- 9600 baud, 8N1
- AUX pin provides busy status (flow control)
- **CAUTION:** GPIO9/10 are SPI flash pins (reconfigurable after boot)

**UART2 — GPS**
- Receives NMEA sentences from Neo-6M
- 9600 baud, 8N1
- GPS TX → GPIO16 (UART2 RX)
- GPS RX ← GPIO17 (UART2 TX) — optional config

**Note:** GPIO 34 is input-only and cannot be used as UART TX. GPS must use GPIO 16 for UART2 RX.

---

## 5. I2C Architecture

### 5.1 Bus Configuration

| Parameter | Value |
|---|---|
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| Pull-up SDA | 4.7kΩ to 3.3V |
| Pull-up SCL | 4.7kΩ to 3.3V |
| Bus voltage | 3.3V |
| Bus speed | 100 kHz (standard) |

### 5.2 Device Address Map

| Device | I2C Address | SDO/AD0 | Power Rail |
|---|---|---|---|
| BMP280 | 0x76 | SDO → GND | VEXT (switched) |
| MPU6050 | 0x68 | AD0 → GND | VEXT (switched) |

### 5.3 Bus Topology

```
ESP32 GPIO 21 (SDA) ────┬──────┬────── 4.7kΩ ──── 3.3V
ESP32 GPIO 22 (SCL) ────┼──────┼────── 4.7kΩ ──── 3.3V
                         │      │
                    ┌────▼───┐ ┌▼──────┐
                    │BMP280  │ │MPU6050│
                    │0x76    │ │0x68   │
                    └────────┘ └───────┘
```

---

## 6. Power Tree

### 6.1 Power Rails

| Rail | Voltage | Source | Consumers | Switched |
|---|---|---|---|---|
| VBAT | 3.0–4.2V | Li-ion cell | AMS1117, CN3065, ADC dividers | No |
| V3V3 | 3.3V | AMS1117-3.3 | ESP32, E22, BMP280 (always-on) | No |
| VEXT | 3.3V | GPIO 25 → N-MOSFET | MPU6050, JSN-SR04T, GPS | Yes |
| VSOLAR | 0–6V | Solar panel | CN3065 input | No |

### 6.2 Power Path

```
Solar Panel (5W, 6V)
    │
    ├──▶ SS14 Schottky (0.3V drop) ──▶ CN3065 VIN+
    │                                     │
    │                               CN3065 BAT+ ──▶ Battery (+)
    │                                     │
    │                               DW01A/FS8205A ──▶ VBAT rail
    │                                     │
    │                    ┌────────────────┤
    │                    │                │
    │              ┌─────▼─────┐    ┌─────▼─────┐
    │              │ AMS1117   │    │ 100k/100k │
    │              │ 3.3V LDO  │    │ Divider   │
    │              └─────┬─────┘    └─────┬─────┘
    │                    │                │
    │              V3V3 Rail         GPIO 36 (ADC)
    │                    │
    │         ┌──────────┼──────────┐
    │         │          │          │
    │    ┌────▼────┐ ┌───▼────┐ ┌──▼──────────┐
    │    │ ESP32   │ │ E22    │ │ N-MOSFET    │
    │    │ 3V3 pin │ │ VCC    │ │ Gate = GPIO25│
    │    └─────────┘ └────────┘ └──────┬──────┘
    │                                   │
    │                            VEXT Rail
    │                                   │
    │                    ┌──────────────┼──────────────┐
    │                    │              │              │
    │              ┌─────▼─────┐ ┌─────▼─────┐ ┌─────▼─────┐
    │              │ BMP280    │ │ MPU6050   │ │ JSN-SR04T │
    │              │ VCC       │ │ VCC       │ │ VCC       │
    │              └───────────┘ └───────────┘ └───────────┘
    │
    └──▶ 200k/100k Divider ──▶ GPIO 39 (Solar ADC)
```

---

## 7. Complete Net List

### 7.1 Power Nets

| Net Name | Voltage | Source | Destinations |
|---|---|---|---|
| VBAT | 3.0–4.2V | Battery via DW01A/FS8205A | AMS1117 VIN, CN3065 BAT+, 100k/100k divider |
| V3V3 | 3.3V | AMS1117 VOUT | ESP32 3V3, E22 VCC, BMP280 VCC, I2C pull-ups |
| VEXT | 3.3V (switched) | N-MOSFET drain | MPU6050 VCC, JSN-SR04T VCC, GPS VCC |
| VSOLAR | 0–6V | Solar panel via SS14 | CN3065 VIN+, 200k/100k divider |
| GND | 0V | Battery (−) | All ground connections |

### 7.2 Signal Nets

| Net Name | ESP32 Pin | Connection | Type |
|---|---|---|---|
| E22_TXD | GPIO 13 | E22 TXD | UART1 TX |
| E22_RXD | GPIO 14 | E22 RXD | UART1 RX |
| E22_AUX | GPIO 4 | E22 AUX | Digital input |
| E22_M0 | GPIO 27 | E22 M0 | Digital output |
| E22_M1 | GPIO 26 | E22 M1 | Digital output |
| GPS_TX | GPIO 16 | Neo-6M TX | UART2 RX |
| GPS_RX | GPIO 17 | Neo-6M RX | UART2 TX |
| I2C_SDA | GPIO 21 | BMP280 SDA, MPU6050 SDA | Bidirectional |
| I2C_SCL | GPIO 22 | BMP280 SCL, MPU6050 SCL | Digital output |
| JSN_TRIG | GPIO 5 | JSN-SR04T TRIG | Digital output |
| JSN_ECHO | GPIO 18 | JSN-SR04T ECHO | Digital input |
| VBAT_ADC | GPIO 36 | 100k/100k divider center | Analog input |
| VSOLAR_ADC | GPIO 39 | 200k/100k divider center | Analog input |
| VEXT_CTRL | GPIO 25 | N-MOSFET gate | Digital output |
| LED_STATUS | GPIO 2 | 330Ω → LED → GND | Digital output |

---

## 8. Required Passive Components

### 8.1 Resistors

| Ref | Value | Tolerance | Package | Purpose | Placement | Circuit |
|---|---|---|---|---|---|---|
| R1 | 4.7kΩ | ±5% | 0805 | I2C SDA pull-up | Near ESP32 | I2C bus |
| R2 | 4.7kΩ | ±5% | 0805 | I2C SCL pull-up | Near ESP32 | I2C bus |
| R3 | 100kΩ | ±1% | 0805 | Battery ADC divider (top) | Near GPIO 36 | ADC |
| R4 | 100kΩ | ±1% | 0805 | Battery ADC divider (bottom) | Near GPIO 36 | ADC |
| R5 | 200kΩ | ±1% | 0805 | Solar ADC divider (top) | Near GPIO 39 | ADC |
| R6 | 100kΩ | ±1% | 0805 | Solar ADC divider (bottom) | Near GPIO 39 | ADC |
| R7 | 330Ω | ±5% | 0805 | Status LED current limiting | Near GPIO 2 | LED |
| R8 | 10kΩ | ±5% | 0805 | GPIO 0 pull-up (normal boot from flash) | Near ESP32 | Boot |
| R9 | 10kΩ | ±5% | 0805 | GPIO 2 pull-down (boot) | Near ESP32 | Boot |
| R10 | 10kΩ | ±5% | 0805 | GPIO 12 pull-down (boot) | Near ESP32 | Boot |
| R11 | 10kΩ | ±5% | 0805 | E22 M0 pull-down (normal mode) | Near E22 | LoRa |
| R12 | 10kΩ | ±5% | 0805 | E22 M1 pull-down (normal mode) | Near E22 | LoRa |
| R13 | 10kΩ | ±5% | 0805 | E22 AUX pull-up (boot safe) | Near E22 | LoRa |

### 8.2 Capacitors

| Ref | Value | Type | Package | Purpose | Placement | Circuit |
|---|---|---|---|---|---|---|
| C1 | 100µF | Electrolytic | 6.3×5.4mm | V3V3 bulk capacitance | Near ESP32 | Power |
| C2 | 100nF | Ceramic | 0805 | E22 VCC decoupling | Near E22 | Radio |
| C3 | 100nF | Ceramic | 0805 | BMP280 VCC decoupling | Near BMP280 | Sensor |
| C4 | 10µF | Ceramic | 0805 | AMS1117 input cap | Near AMS1117 | Power |
| C5 | 22µF | Ceramic | 0805 | AMS1117 output cap | Near AMS1117 | Power |

**Note:** ESP32-WROOM-32 DevKit has onboard decoupling caps. External caps may not be needed for ESP32 itself.

### 8.3 Protection Components

| Ref | Part | Package | Purpose | Circuit |
|---|---|---|---|---|
| D1 | SS14 Schottky | SMA | Solar reverse current blocking | Solar → CN3065 |
| F1 | MF-MSMF100 | 1812 | 1A resettable polyfuse | VBAT → AMS1117 |
| U4 | DW01A + FS8205A | SOT-23-6 | Li-ion protection | Battery |

---

## 9. LEDs

### 9.1 Status LED

| Parameter | Value |
|---|---|
| GPIO | GPIO 2 |
| Color | Green (recommended) |
| Current limiting | 330Ω (R7) |
| Forward voltage | ~2.0V |
| Operating current | (3.3V − 2.0V) / 330Ω ≈ 3.9mA |
| Connection | GPIO 2 → R7 → LED Anode → LED Cathode → GND |

**Boot consideration:** GPIO 2 is a boot strap pin. The 330Ω LED load ensures it stays LOW at boot (normal mode).

---

## 10. Switches

### 10.1 Power Switch

| Parameter | Value |
|---|---|
| Type | SPST slide switch |
| Position | Between battery (+) and VBAT rail |
| Current rating | ≥1A |
| Purpose | Main power on/off |

### 10.2 Reset Switch

| Parameter | Value |
|---|---|
| Type | Momentary push button |
| Connection | ESP32 EN pin → GND (via switch) |
| Purpose | Manual reset |

### 10.3 Boot Switch

| Parameter | Value |
|---|---|
| Type | Momentary push button |
| Connection | GPIO 0 → GND (via switch) |
| Purpose | Enter download mode (hold during reset) |

---

## 11. Connectors

| Connector | Type | Pins | Purpose | Notes |
|---|---|---|---|---|
| J1 | JST-PH-2 | 2 | Battery | Red = VBAT+, Black = GND |
| J2 | JST-PH-2 | 2 | Solar panel | Orange = VSOLAR+, Black = GND |
| J3 | Header 2×3 | 6 | E22-400T22S | VCC, GND, TXD, RXD, M0, M1 |
| J4 | Header 1×4 | 4 | BMP280 | VCC, GND, SDA, SCL |
| J5 | Header 1×4 | 4 | MPU6050 | VCC, GND, SDA, SCL |
| J6 | Header 1×4 | 4 | JSN-SR04T | VCC, GND, TRIG, ECHO |
| J7 | Header 1×4 | 4 | GPS Neo-6M | VCC, GND, TX, RX |
| J8 | Header 1×3 | 3 | Debug UART | TX, RX, GND |
| J9 | Micro-USB | — | Programming | On ESP32 DevKit |

---

## 12. Test Points

| TP | Net | Location | Purpose |
|---|---|---|---|
| TP1 | VBAT | Battery + terminal | Battery voltage measurement |
| TP2 | V3V3 | AMS1117 VOUT | 3.3V rail verification |
| TP3 | VEXT | N-MOSFET drain | Sensor power verification |
| TP4 | GND | Common ground | Reference point |
| TP5 | I2C_SDA | GPIO 21 | I2C bus debug |
| TP6 | I2C_SCL | GPIO 22 | I2C bus debug |
| TP7 | E22_TXD | E22 TXD pin | LoRa UART debug |
| TP8 | E22_AUX | E22 AUX pin | Radio status |
| TP9 | VBAT_ADC | GPIO 36 | Battery ADC calibration |
| TP10 | VSOLAR_ADC | GPIO 39 | Solar ADC calibration |

---

## 13. Schematic Sheet Structure

| Sheet | Title | Contents |
|---|---|---|
| 1 | Power | Solar input, CN3065 charger, battery, protection, AMS1117, VEXT switch, ADC dividers |
| 2 | MCU | ESP32-WROOM-32, boot straps, reset/boot switches, decoupling, USB |
| 3 | Sensors | BMP280, MPU6050, I2C pull-ups, JSN-SR04T |
| 4 | LoRa | E22-400T22S, mode pull-ups, AUX pull-up, antenna connector |
| 5 | GPS | Neo-6M, power switching, antenna |
| 6 | Connectors | All connectors, test points, LED |
| 7 | Bill of Materials | Complete BOM |

---

**END OF SCHEMATIC CAPTURE PACKAGE**
