# V1 Schematic Requirements

**Date:** 2026-08-19
**Hardware Freeze:** V1.0 — FINAL
**Target:** ESP32-WROOM-32 + EBYTE E22-400T22S (433 MHz) + Sensors + Li-ion Solar
**Purpose:** Engineering input for KiCad/EasyEDA schematic capture

> **AUTHORITATIVE SOURCE:** This document and `docs/V1_Hardware_Integration_Package.md` are the only approved references for schematic capture. All component values, pin assignments, and interfaces are frozen.

---

## SECTION 1 — Schematic Scope

### 1.1 In Scope

The schematic must capture:

1. **ESP32-WROOM-32 DevKit** — MCU module with all GPIO breakout
2. **EBYTE E22-400T22S** — UART LoRa radio module (433 MHz)
3. **u-blox Neo-6M** — GPS module (optional V1)
4. **BMP280** — Barometric pressure sensor (I2C)
5. **MPU-6050** — Accelerometer/gyroscope (I2C)
6. **JSN-SR04T** — Waterproof ultrasonic water level sensor
7. **Power system** — Solar panel input, CN3065 charger, battery protection, AMS1117-3.3 LDO, VEXT switch
8. **ADC voltage dividers** — Battery voltage, solar voltage
9. **Protection** — Schottky diode, polyfuse, TVS (if applicable)
10. **Connectors** — Battery, solar, sensors, debug, programming
11. **Status LED** — Boot/status indicator
12. **Pull-ups** — I2C bus pull-ups

### 1.2 Out of Scope

1. Custom PCB layout (this is breadboard prototype phase)
2. Enclosure design
3. Antenna matching network (module has integrated PA)
4. EMI filtering beyond decoupling
5. OTA update circuitry
6. External LTE/WiFi gateway

---

## SECTION 2 — System Block Diagram

```
┌─────────────────────────────────────────────────────────────────────────┐
│                    V1 SYSTEM BLOCK DIAGRAM                               │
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

### 2.1 Engineering Explanation

The system is a solar-powered autonomous buoy node. Power flows from the 5W 6V solar panel through an SS14 Schottky diode (reverse current blocking) to a CN3065 Li-ion charger. The charger manages CC/CV charging of a Samsung INR18650-30Q cell (4.2V termination). A DW01A+FS8205A protection board prevents over-discharge below 2.5V.

The battery feeds two rails:
- **V3V3 (always-on):** AMS1117-3.3 LDO powers ESP32-WROOM-32 and E22-400T22S continuously
- **VEXT (switched):** N-MOSFET controlled by GPIO 25 powers BMP280, MPU6050, JSN-SR04T, and Neo-6M GPS only when active

The ESP32-WROOM-32 communicates with:
- E22-400T22S via UART1 (GPIO 13/14, remapped from default 9/10) for LoRa mesh networking
- BMP280 + MPU6050 via I2C (GPIO 21/22) for environmental sensing
- JSN-SR04T via GPIO trigger/echo (GPIO 5/18) for water level measurement
- Neo-6M via UART2 (GPIO 16/17) for GPS positioning (optional V1)

---

## SECTION 3 — Power Requirements

### 3.1 Voltage Requirements

| Rail | Voltage | Source | Consumers | Tolerance |
|---|---|---|---|---|
| VBAT | 3.0–4.2V | Li-ion cell | AMS1117 input, CN3065 BAT+, ADC divider | ±0.1V (measured) |
| V3V3 | 3.3V | AMS1117-3.3 | ESP32, E22-400T22S, BMP280 (always-on) | ±0.1V |
| VEXT | 3.3V | GPIO 25 → N-MOSFET | MPU6050, JSN-SR04T, Neo-6M GPS | ±0.1V (when ON) |
| VSOLAR | 0–6V | Solar panel | CN3065 input | Panel-dependent |

### 3.2 Current Requirements

| Condition | Current Draw | Duration | Frequency |
|---|---|---|---|
| ESP32 boot | 30–50 mA | 2s | Every wake cycle |
| ESP32 active (WiFi OFF) | 20–30 mA | 6.2s | Every wake cycle |
| ESP32 deep sleep | 10–15 µA | 294s | 97.9% of cycle |
| E22 TX (+22 dBm) | 100–120 mA | 0.1s | Every TX burst |
| E22 RX | 5–8 mA | 3s | RX window |
| E22 sleep (M0/M1 power-save) | 1–2 µA | 294s | During sleep |
| BMP280 forced mode | 2–3 mA | 40ms | Every sensor read |
| BMP280 sleep | 0.1 µA | 294s | During sleep |
| MPU6050 active | 3.9 mA | 40ms | Every sensor read |
| MPU6050 sleep | 5 µA | 294s | During sleep |
| JSN-SR04T active | 5–10 mA | 40ms | Every sensor read |
| Neo-6M acquisition | 30–50 mA | 2–5 min | Cold start only |
| Neo-6M tracking | 30–35 mA | Continuous | When powered |
| AMS1117 quiescent | 5 mA | Continuous | **Always flows** |
| CN3065 quiescent | 0.3 mA | Continuous | Always flows |

### 3.3 Peak Current Conditions

| Peak | Current | Source | Duration |
|---|---|---|---|
| ESP32 boot + E22 TX | ~180 mA | ESP32 (50mA) + E22 TX (120mA) + sensors (10mA) | <1s |
| GPS acquisition + E22 TX | ~230 mA | GPS (50mA) + E22 TX (120mA) + ESP32 (50mA) | <1s |
| **Worst-case total** | **~230 mA** | All peripherals active simultaneously | <1s |

### 3.4 Brownout Conditions

| Scenario | VBAT | V3V3 at ESP32 | Impact |
|---|---|---|---|
| Battery at 3.0V + AMS1117 | 3.0V | **1.9V (FAILS)** | Brownout reset — AMS1117 dropout = 1.1V |
| Battery at 3.7V + AMS1117 | 3.7V | 3.3V (marginal) | 0.4V headroom — may dip during TX |
| Battery at 4.2V + AMS1117 | 4.2V | 3.3V (normal) | 0.9V headroom — adequate |
| E22 TX burst on 3.7V | 3.7V | Dips to ~2.8V | Brownout possible during 120mA TX spike |

**⚠ CRITICAL:** AMS1117-3.3 with Li-ion (4.2V max) can only discharge to ~4.4V before regulation fails. Effective capacity is ~200 mAh (6.7% of 3000 mAh). **This must be resolved before deployment** (replace with buck-boost converter).

### 3.5 Power Failure Conditions

| Condition | Detection | Response |
|---|---|---|
| VBAT < 3.0V | ADC reading on GPIO 36 | Reduce sampling rate |
| VBAT < 2.5V | ADC reading on GPIO 36 | Enter emergency sleep |
| VBAT < 2.0V | DW01A protection cutoff | Hardware disconnect |
| V3V3 brownout | ESP32 internal BOR | Auto-reset, retry from NVS |
| VEXT failure | GPIO 25 feedback [UNKNOWN] | Sensor fault flags |

---

## SECTION 4 — Complete Net List Requirements

### 4.1 ESP32-WROOM-32

| Pin | Net Name | Direction | Connection | Voltage | Notes |
|---|---|---|---|---|---|
| 3V3 | V3V3 | Power in | AMS1117 VOUT | 3.3V | Main power rail |
| GND | GND | Ground | Common ground | 0V | All grounds connect here |
| VIN | VBAT | Power in | Battery via polyfuse | 3.0–4.2V | If using DevKit VIN pin |
| GPIO 0 | BOOT_SEL | Strapping | Must be LOW at boot | — | Pull-down 10kΩ |
| GPIO 1 | UART0_TX | Output | USB-Serial RX | 3.3V | Reserved for debug |
| GPIO 2 | LED_STATUS | Output | 330Ω → LED → GND | 3.3V | Status indicator |
| GPIO 3 | UART0_RX | Input | USB-Serial TX | 3.3V | Reserved for debug |
| GPIO 4 | E22_AUX | Input | E22 AUX pin | 3.3V | Module status |
| GPIO 5 | JSN_TRIG | Output | JSN-SR04T TRIG | 3.3V | 10µs trigger pulse |
| GPIO 13 | UART1_TX | Output | E22 RXD | 3.3V | LoRa data to radio (remapped from GPIO 9) |
| GPIO 14 | UART1_RX | Input | E22 TXD | 3.3V | LoRa data from radio (remapped from GPIO 10) |
| GPIO 12 | STRAP12 | Strapping | Must be LOW at boot | — | Pull-down 10kΩ |
| GPIO 16 | UART2_RX | Input | Neo-6M TX | 3.3V | GPS NMEA sentences |
| GPIO 17 | UART2_TX | Output | Neo-6M RX | 3.3V | GPS config (optional) |
| GPIO 18 | JSN_ECHO | Input | JSN-SR04T ECHO | ≤3.3V | Echo pulse width |
| GPIO 21 | I2C_SDA | Bidirectional | BMP280 SDA + MPU6050 SDA | 3.3V | 4.7kΩ pull-up |
| GPIO 22 | I2C_SCL | Output | BMP280 SCL + MPU6050 SCL | 3.3V | 4.7kΩ pull-up |
| GPIO 25 | VEXT_CTRL | Output | N-MOSFET Gate | 3.3V | HIGH = sensors ON |
| GPIO 26 | E22_M1 | Output | E22 M1 | 3.3V | LoRa mode select |
| GPIO 27 | E22_M0 | Output | E22 M0 | 3.3V | LoRa mode select |
| GPIO 16 | GPS_TX | Input | Neo-6M TX | 3.3V | UART2 RX |
| GPIO 36 | BAT_ADC | ADC input | 100k/100k divider center | 0–3.3V | Battery voltage |
| GPIO 39 | SOL_ADC | ADC input | 200k/100k divider center | 0–3.3V | Solar voltage |

**Reserved pins (DO NOT CONNECT):** GPIO 6, 7, 8, 11 (SPI Flash)
**Strapping pins (must be LOW at boot):** GPIO 0, 2, 12

### 4.2 EBYTE E22-400T22S

| E22 Pin | Net Name | Direction | Connection | Voltage | Notes |
|---|---|---|---|---|---|
| VCC | V3V3 | Power in | 3.3V rail | 3.3V | Always-on |
| GND | GND | Ground | Common ground | 0V | |
| TXD | E22_TXD | Output | ESP32 GPIO 13 (UART1_TX) | 3.3V | Radio → MCU |
| RXD | E22_RXD | Input | ESP32 GPIO 14 (UART1_RX) | 3.3V | MCU → Radio |
| AUX | E22_AUX | Output | ESP32 GPIO 4 | 3.3V | HIGH = busy |
| M0 | E22_M0 | Input | ESP32 GPIO 27 | 3.3V | Mode bit 0 |
| M1 | E22_M1 | Input | ESP32 GPIO 26 | 3.3V | Mode bit 1 |

**Mode Truth Table:**

| M1 | M0 | Mode | Use |
|---|---|---|---|
| 0 | 0 | Normal | Transparent UART ↔ LoRa |
| 0 | 1 | Wake-up | Adds preamble |
| 1 | 0 | Power-save | WOR (wake on radio) |
| 1 | 1 | Configuration | AT commands |

**Boot default:** M0=LOW, M1=LOW (Normal mode). Add 10kΩ pull-downs to GND.

### 4.3 u-blox Neo-6M (Optional V1)

| Neo-6M Pin | Net Name | Direction | Connection | Voltage | Notes |
|---|---|---|---|---|---|
| VCC | VEXT | Power in | Switched 3.3V rail | 3.3V | OFF during sleep |
| GND | GND | Ground | Common ground | 0V | |
| TX | GPS_TX | Output | ESP32 GPIO 16 (UART2 RX) | 3.3V | NMEA @ 9600 baud |
| RX | GPS_RX | Input | ESP32 GPIO 17 (UART2_TX) | 3.3V | Config commands |

### 4.4 BMP280

| BMP280 Pin | Net Name | Direction | Connection | Voltage | Notes |
|---|---|---|---|---|---|
| VCC | VEXT | Power in | Switched 3.3V rail | 3.3V | OFF during sleep |
| GND | GND | Ground | Common ground | 0V | |
| SDA | I2C_SDA | Bidirectional | ESP32 GPIO 21 | 3.3V | 4.7kΩ pull-up |
| SCL | I2C_SCL | Output | ESP32 GPIO 22 | 3.3V | 4.7kΩ pull-up |
| SDO | GND | — | Ground | 0V | Sets I2C address to 0x76 |
| CSB | VEXT | — | 3.3V (VEXT) | 3.3V | Selects I2C mode |

### 4.5 MPU6050

| MPU6050 Pin | Net Name | Direction | Connection | Voltage | Notes |
|---|---|---|---|---|---|
| VCC | VEXT | Power in | Switched 3.3V rail | 3.3V | OFF during sleep |
| GND | GND | Ground | Common ground | 0V | |
| SDA | I2C_SDA | Bidirectional | ESP32 GPIO 21 (shared) | 3.3V | Address 0x68 |
| SCL | I2C_SCL | Output | ESP32 GPIO 22 (shared) | 3.3V | Address 0x68 |
| AD0 | GND | — | Ground | 0V | Sets I2C address to 0x68 |
| INT | NC | — | Not connected | — | Optional interrupt |

### 4.6 JSN-SR04T

| JSN-SR04T Pin | Net Name | Direction | Connection | Voltage | Notes |
|---|---|---|---|---|---|
| VCC | VEXT | Power in | Switched 3.3V rail | 3.3V | OFF during sleep |
| GND | GND | Ground | Common ground | 0V | |
| TRIG | JSN_TRIG | Input | ESP32 GPIO 5 | 3.3V | 10µs trigger pulse |
| ECHO | JSN_ECHO | Output | ESP32 GPIO 18 | ≤3.3V | Echo pulse width |

---

## SECTION 5 — Connector Requirements

### 5.1 Connector Specifications

| Connector | Type | Pins | Purpose | Notes |
|---|---|---|---|---|
| Battery | JST-PH-2 (2-pin) | 2 | Li-ion cell connection | **Polarity critical** — mark clearly |
| Solar Panel | JST-PH-2 (2-pin) | 2 | Solar panel input | **Polarity critical** — SS14 orientation |
| JSN-SR04T | JST-PH-3 (3-pin) or header | 4 | Water level sensor | Waterproof connector preferred |
| BMP280 | Header (4-pin) | 4 | I2C sensor breakout | 2.54mm pitch |
| MPU6050 | Header (4-pin) | 4 | I2C sensor breakout | 2.54mm pitch |
| Neo-6M | Header (4-pin) | 4 | GPS module | 2.54mm pitch |
| E22-400T22S | Header (7-pin) | 7 | LoRa radio module | 2.54mm pitch |
| Debug | Header (3-pin) | 3 | UART0 TX/RX/GND | 2.54mm pitch |
| USB | Micro-USB or USB-C | — | Programming/debug | On ESP32 DevKit |

### 5.2 Connector Pinout Details

**Battery Connector (JST-PH-2):**
| Pin | Net | Color (recommended) |
|---|---|---|
| 1 | VBAT+ | Red |
| 2 | GND | Black |

**Solar Panel Connector (JST-PH-2):**
| Pin | Net | Color (recommended) |
|---|---|---|
| 1 | VSOLAR+ | Orange |
| 2 | GND | Black |

**E22-400T22S Header (7-pin):**
| Pin | Net | Direction |
|---|---|---|
| 1 | V3V3 | Power |
| 2 | GND | Ground |
| 3 | E22_TXD | Module → MCU |
| 4 | E22_RXD | MCU → Module |
| 5 | E22_AUX | Module → MCU |
| 6 | E22_M0 | MCU → Module |
| 7 | E22_M1 | MCU → Module |

---

## SECTION 6 — Protection Requirements

### 6.1 Reverse Polarity Protection

| Component | Location | Purpose | Value |
|---|---|---|---|
| SS14 Schottky Diode | Solar panel → CN3065 | Prevent reverse current from battery to panel at night | 1A, 40V, VF≈0.3V |

**Status:** [VERIFIED] — specified in frozen BOM.

### 6.2 Battery Protection

| Component | Location | Purpose | Value |
|---|---|---|---|
| DW01A + FS8205A | On battery cell | Over-discharge (2.5V cutoff), overcurrent (3A), short-circuit | 1S Li-ion protection IC |
| 1A Resettable Polyfuse | VBAT → AMS1117 | Overcurrent protection | MF-MSMF100 (hold 1A, trip 2A) |

**Status:** [VERIFIED] — specified in frozen BOM.

### 6.3 Input Protection

| Component | Location | Purpose | Value |
|---|---|---|---|
| [UNKNOWN] TVS | Solar input | Clamp voltage spikes from panel | [UNKNOWN — needs specification] |

**Status:** [UNKNOWN] — TVS not in frozen BOM but recommended for panel input.

### 6.4 Decoupling Capacitors

| Component | Location | Purpose | Value | Quantity |
|---|---|---|---|---|
| [UNKNOWN] ceramic | ESP32 3V3 pin | MCU decoupling | [UNKNOWN — DevKit has onboard caps] | On DevKit |
| [UNKNOWN] ceramic | E22 VCC pin | Radio decoupling | [UNKNOWN — 100nF typical] | 1 |
| [UNKNOWN] electrolytic | V3V3 rail bulk | Bulk capacitance for TX spikes | [UNKNOWN — 100µF typical] | 1 |
| [UNKNOWN] ceramic | BMP280 VCC | Sensor decoupling | [UNKNOWN — 100nF typical] | 1 |

**Status:** [UNKNOWN] — exact values need bench verification. DevKit has onboard decoupling; external caps may be needed for E22 TX spikes.

### 6.5 ESD Considerations

| Interface | Risk | Mitigation |
|---|---|---|
| USB-Serial | Electrostatic discharge from handling | On DevKit (USB ESD protection) |
| E22 antenna port | Lightning/RF ESD | [UNKNOWN — E22 module may have internal TVS] |
| I2C bus | ESD from sensor cable handling | Pull-ups provide some protection; add TVS if needed |
| Battery connector | Short circuit | DW01A/FS8205A protection |

### 6.6 I2C Pull-ups

| Component | Location | Purpose | Value |
|---|---|---|---|
| Resistor | GPIO 21 → V3V3 | I2C SDA pull-up | 4.7kΩ ±5% |
| Resistor | GPIO 22 → V3V3 | I2C SCL pull-up | 4.7kΩ ±5% |

**Status:** [VERIFIED] — required for reliable I2C (ESP32 internal pull-ups too weak).

---

## SECTION 7 — Power Integrity Requirements

### 7.1 Current Spikes

| Spike Source | Peak Current | Duration | Mitigation |
|---|---|---|---|
| ESP32 WiFi TX | 170 mA | <100ms | WiFi OFF in firmware (not used) |
| ESP32 boot | 50 mA | 2s | Bulk cap on V3V3 |
| E22 TX burst | 120 mA | 100ms | **100µF cap near E22 VCC** |
| GPS acquisition | 50 mA | 2–5 min | VEXT switching limits duration |
| All sensors + E22 TX | 180 mA | <1s | Bulk cap + current-limited supply |

### 7.2 Required Schematic Considerations

1. **100µF bulk capacitor on V3V3 rail** — handles E22 TX spikes without brownout
2. **100nF ceramic near E22 VCC** — high-frequency decoupling for radio
3. **100nF ceramic near ESP32 3V3** — if DevKit caps are insufficient
4. **AMS1117 input cap** — [UNKNOWN value, check datasheet; typically 10µF]
5. **AMS1117 output cap** — [UNKNOWN value, check datasheet; typically 22µF]

### 7.3 Grounding Strategy

- **Single-point ground** at battery negative terminal
- **Star ground topology** — power ground and signal ground meet at battery
- **Keep E22 TX current return path short** — minimize ground loop
- **I2C ground** — shared with MCU ground (short traces)

---

## SECTION 8 — PCB Preparation Constraints

### 8.1 Placement Constraints

| Component | Placement Rule | Reason |
|---|---|---|
| ESP32-WROOM-32 | Center of board, across breadboard channel | All GPIO accessible |
| E22-400T22S | Near GPIO 13/14 (short UART wires) | Minimize UART trace length |
| BMP280 + MPU6050 | On opposite sides of I2C bus | Signal integrity |
| JSN-SR04T connector | Near GPIO 5/18 | Short trigger/echo traces |
| Voltage dividers | Near GPIO 36/39 | Short ADC traces |
| E22 antenna connector | Board edge, away from MCU | RF isolation |

### 8.2 Routing Constraints

| Constraint | Requirement | Reason |
|---|---|---|
| I2C bus length | <10cm total | Capacitive loading at 100kHz |
| UART traces (E22) | <15cm, matched length | 9600 baud (forgiving) |
| ADC traces | <5cm, away from digital | Minimize noise coupling |
| Power traces | >20 mil width for V3V3 | Handle 200mA+ peaks |
| Ground plane | Continuous under MCU | Return current path |

### 8.3 Grounding Requirements

- **Ground pour** on both layers (if 2-layer PCB)
- **No ground cuts** under I2C or UART traces
- **Star ground** at battery terminal for power currents
- **Analog ground** separate from power ground (connect at single point)

### 8.4 RF Considerations

| Consideration | Requirement | Notes |
|---|---|---|
| E22 antenna placement | Board edge, 5mm clearance | No copper under antenna |
| 433 MHz trace matching | [UNKNOWN — module has integrated PA] | Module handles matching |
| SMA connector | Edge-mounted, 50Ω feed | Match to antenna impedance |
| Keep-out zone | Under antenna whip | No components, no copper |

### 8.5 GPS Considerations

| Consideration | Requirement | Notes |
|---|---|---|
| Neo-6M antenna | External patch antenna | Must have sky view |
| UART traces | <20cm | 9600 baud (forgiving) |
| VEXT switching | Neo-6M on VEXT rail | OFF during deep sleep |
| Cold start time | 2–5 minutes | Firmware must handle gracefully |

### 8.6 Sensor Placement Considerations

| Sensor | Placement | Notes |
|---|---|---|
| BMP280 | Inside enclosure, on PCB | Barometric reference; always-on rail |
| MPU6050 | On PCB, near center | Tilt detection; VEXT rail |
| JSN-SR04T | External, via cable | Waterproof probe; GPIO connection |
| Neo-6M | External, via cable | GPS antenna needs sky view |

---

## SECTION 9 — Bring-Up Support Requirements

### 9.1 Test Points

| Test Point | Net | Location | Purpose |
|---|---|---|---|
| TP1 | VBAT | Battery + terminal | Measure battery voltage |
| TP2 | V3V3 | AMS1117 VOUT | Verify 3.3V regulation |
| TP3 | VEXT | N-MOSFET drain | Verify sensor power switching |
| TP4 | GND | Common ground | Reference point |
| TP5 | I2C_SDA | GPIO 21 | Debug I2C bus |
| TP6 | I2C_SCL | GPIO 22 | Debug I2C bus |
| TP7 | E22_TXD | E22 pin TXD | Debug LoRa UART |
| TP8 | E22_AUX | E22 pin AUX | Monitor radio status |
| TP9 | BAT_ADC | GPIO 36 | Calibrate battery ADC |
| TP10 | SOL_ADC | GPIO 39 | Calibrate solar ADC |

### 9.2 Programming Header

| Header | Pins | Purpose |
|---|---|---|
| USB (on DevKit) | Micro-USB/USB-C | Firmware upload, serial debug |
| UART0 breakout | GPIO 1 (TX), GPIO 3 (RX), GND | External USB-Serial adapter |

### 9.3 Debug Access

| Interface | Access | Baud | Purpose |
|---|---|---|---|
| Serial Monitor | USB (UART0) | 115200 | Boot messages, debug output |
| Serial Commands | USB (UART0) | 115200 | Runtime configuration (NODE, FREQ, TX, etc.) |
| I2C Scanner | Firmware | — | Detect BMP280 (0x76) + MPU6050 (0x68) |
| AT Commands | E22 config mode | 9600 | LoRa module configuration |

### 9.4 Power Measurement Points

| Measurement | Method | Expected Value |
|---|---|---|
| Deep sleep current | µA meter in series with battery | <50µA (target) |
| E22 TX current | mA meter in series with V3V3 | 100–120 mA |
| BMP280 active current | mA meter in series with VEXT | 2–3 mA |
| AMS1117 quiescent | mA meter in series with VBAT | ~5 mA |

---

## SECTION 10 — Verification Checklist

### 10.1 Power System

| Item | Check | Status |
|---|---|---|
| SS14 diode orientation | Anode = solar, cathode = CN3065 | □ |
| CN3065 wiring | VIN = solar, BAT = battery | □ |
| DW01A/FS8205A on battery | Protection board in series | □ |
| Polyfuse in series | Between VBAT and AMS1117 | □ |
| AMS1117 orientation | VIN = battery, VOUT = 3.3V, GND = ground | □ |
| VEXT switching | GPIO 25 → N-MOSFET gate, drain = VEXT | □ |
| Battery divider | 100k/100k to GPIO 36 | □ |
| Solar divider | 200k/100k to GPIO 39 | □ |

### 10.2 MCU Connections

| Item | Check | Status |
|---|---|---|
| GPIO 0 pull-up | 10kΩ to 3.3V (normal boot from flash) | □ |
| GPIO 2 LED | 330Ω series to LED to GND | □ |
| GPIO 12 pull-down | 10kΩ to GND (normal boot) | □ |
| GPIO 6/7/8/11 not connected | SPI flash — DO NOT USE | □ |
| USB-Serial connected | GPIO 1/3 to USB bridge | □ |

### 10.3 Radio Connections

| Item | Check | Status |
|---|---|---|
| E22 VCC to V3V3 | 3.3V always-on | □ |
| E22 TXD to GPIO 13 | UART1 TX | □ |
| E22 RXD to GPIO 14 | UART1 RX | □ |
| E22 AUX to GPIO 4 | Status/interrupt | □ |
| E22 M0 to GPIO 27 | Pull-down 10kΩ (normal mode) | □ |
| E22 M1 to GPIO 26 | Pull-down 10kΩ (normal mode) | □ |
| 433 MHz antenna connected | **BEFORE power-on** | □ |

### 10.4 GPS Connections

| Item | Check | Status |
|---|---|---|
| Neo-6M VCC to VEXT | Switched power | □ |
| Neo-6M TX to GPIO 34 | NMEA input (input-only pin) | □ |
| Neo-6M RX to GPIO 17 | Config output (optional) | □ |
| GPS antenna has sky view | External patch antenna | □ |

### 10.5 Sensor Connections

| Item | Check | Status |
|---|---|
| BMP280 VCC to VEXT | Switched power | □ |
| BMP280 SDA to GPIO 21 | I2C bus | □ |
| BMP280 SCL to GPIO 22 | I2C bus | □ |
| BMP280 SDO to GND | Address 0x76 | □ |
| BMP280 CSB to VEXT | I2C mode | □ |
| MPU6050 VCC to VEXT | Switched power | □ |
| MPU6050 SDA to GPIO 21 | Shared I2C bus | □ |
| MPU6050 SCL to GPIO 22 | Shared I2C bus | □ |
| MPU6050 AD0 to GND | Address 0x68 | □ |
| JSN-SR04T VCC to VEXT | Switched power | □ |
| JSN-SR04T TRIG to GPIO 5 | Trigger pulse | □ |
| JSN-SR04T ECHO to GPIO 18 | Echo pulse | □ |
| I2C pull-ups present | 4.7kΩ on SDA and SCL | □ |

### 10.6 Connectors

| Item | Check | Status |
|---|---|---|
| Battery connector polarity | Red = VBAT+, Black = GND | □ |
| Solar connector polarity | Orange = VSOLAR+, Black = GND | □ |
| Sensor connectors keyed | Cannot reverse insertion | □ |
| Debug header accessible | GPIO 1/3/GND breakout | □ |

### 10.7 Test Points

| Item | Check | Status |
|---|---|---|
| TP1 (VBAT) accessible | Battery voltage measurement | □ |
| TP2 (V3V3) accessible | 3.3V rail verification | □ |
| TP3 (VEXT) accessible | Sensor power verification | □ |
| TP4 (GND) accessible | Reference ground | □ |

### 10.8 Programming Interface

| Item | Check | Status |
|---|---|---|
| USB port accessible | Firmware upload | □ |
| Reset button accessible | Manual reset | □ |
| Boot button accessible | Download mode entry | □ |

---

## SECTION 11 — Open Engineering Questions

### OPEN QUESTIONS BEFORE SCHEMATIC CAPTURE

| # | Question | Impact | Priority | Status |
|---|---|---|---|---|
| OQ-1 | **Should AMS1117-3.3 be replaced with a buck-boost converter?** AMS1117 dropout = 1.1V makes only ~200 mAh accessible from Li-ion (4.2V max). Battery life = 1.3 days without solar. | **CRITICAL** — affects power section schematic | **P0** | [OPEN — documented in `POWER_ANALYSIS_V1.md` §7.1] |
| OQ-2 | **What is the exact E22-400T22S AT command set?** The module datasheet was not found online. Bench testing required to verify AT commands. | HIGH — affects firmware driver | P1 | [UNKNOWN — requires bench testing] |
| OQ-3 | **What decoupling capacitors does the E22-400T22S need?** Module datasheet specifies recommended external caps. | MEDIUM — affects schematic | P1 | [UNKNOWN — requires datasheet] |
| OQ-4 | **Does the E22-400T22S AUX pin need a series resistor?** Logic levels compatible with ESP32, but current limiting may be needed. | LOW — affects GPIO protection | P2 | [UNKNOWN — requires datasheet] |
| OQ-5 | **What is the JSN-SR04T echo voltage at 3.3V supply?** If echo exceeds 3.3V, a voltage divider is needed on GPIO 18. | MEDIUM — affects GPIO protection | P1 | [UNKNOWN — requires bench measurement] |
| OQ-6 | **What is the BMP280 breakout board pull-up configuration?** Some boards have onboard pull-ups that may conflict with external 4.7kΩ. | LOW — affects I2C bus | P2 | [UNKNOWN — requires bench verification] |
| OQ-7 | **What is the MPU6050 breakout board pull-up configuration?** Same concern as BMP280. | LOW — affects I2C bus | P2 | [UNKNOWN — requires bench verification] |
| OQ-8 | **Is the AMS1117 quiescent current (5mA) acceptable for deployment?** Makes deep sleep pointless (5mA >> 18µA sleep target). | HIGH — affects power architecture | P1 | [VERIFIED — documented, bench measurement pending] |
| OQ-9 | **What TVS diode is needed for the solar panel input?** Protects CN3065 from voltage spikes. | MEDIUM — affects protection circuit | P1 | [UNKNOWN — not in frozen BOM] |
| OQ-10 | **What is the Neo-6M cold-start time in the target environment?** Affects telemetry delay after wake. | LOW — affects firmware timing | P2 | [ASSUMED — 2–5 minutes, needs field verification] |
| OQ-11 | **Should the N-MOSFET VEXT switch include a gate pull-down?** Ensures VEXT stays OFF during ESP32 boot (GPIO 25 state undefined). | MEDIUM — affects power sequencing | P1 | [PROPOSED — add 10kΩ pull-down to GND] |
| OQ-12 | **What is the correct PROG resistor value for CN3065?** Sets charge current. 500mA recommended for 3000mAh cell. | MEDIUM — affects charging | P1 | [UNKNOWN — requires datasheet calculation] |

---

## 12. Appendix: BOM Cross-Reference

| # | Component | Frozen Part | Quantity | Est. Cost | Source | Notes |
|---|---|---|---|---|---|---|
| 1 | MCU | ESP32-WROOM-32 DevKit | 1 | $3.00 | AliExpress | Main controller |
| 2 | LoRa Radio | EBYTE E22-400T22S | 1 | $2.50 | AliExpress | 433 MHz UART |
| 3 | GPS (optional) | u-blox Neo-6M | 1 | $3.00 | AliExpress | Optional V1 |
| 4 | Water Level | JSN-SR04T | 1 | $2.00 | AliExpress | Waterproof ultrasonic |
| 5 | Barometer | BMP280 | 1 | $1.00 | AliExpress | I2C 0x76 |
| 6 | IMU | MPU-6050 (GY-521) | 1 | $1.50 | AliExpress | I2C 0x68 |
| 7 | Battery | Samsung INR18650-30Q | 1 | $3.00 | AliExpress | 3000mAh Li-ion |
| 8 | Protection | DW01A + FS8205A | 1 | $0.50 | AliExpress | 1S Li-ion protection |
| 9 | Charger | CN3065 module | 1 | $1.00 | AliExpress | Solar charging |
| 10 | Regulator | AMS1117-3.3 | 1 | $0.20 | AliExpress | LDO (or TPS61023) |
| 11 | Solar Panel | 5W 6V | 1 | $5.00 | AliExpress | Power source |
| 12 | Antenna | 433 MHz 6dBi SMA | 1 | $2.00 | AliExpress | Matched to E22 |
| 13 | Diode | SS14 Schottky | 1 | $0.10 | AliExpress | Reverse blocking |
| 14 | Polyfuse | MF-MSMF100 | 1 | $0.30 | AliExpress | 1A resettable |
| 15 | Resistor 4.7kΩ | 0805 | 2 | $0.02 | — | I2C pull-ups |
| 16 | Resistor 100kΩ | 0805 | 2 | $0.02 | — | Battery ADC divider |
| 17 | Resistor 200kΩ | 0805 | 1 | $0.01 | — | Solar ADC divider |
| 18 | Resistor 330Ω | 0805 | 1 | $0.01 | — | Status LED |
| 19 | Resistor 10kΩ | 0805 | 4 | $0.04 | — | Pull-downs (GPIO 0/2/12, E22 M0/M1) |
| 20 | LED | 3mm Green | 1 | $0.05 | — | Status indicator |
| 21 | JST-PH-2 | 2-pin | 2 | $0.20 | — | Battery + Solar |
| 22 | Header 2.54mm | Male/female | ~40 pins | $0.50 | — | Sensor connections |
| **TOTAL** | | | | **~$25.90** | | Per node (bench) |

---

**END OF V1 SCHEMATIC REQUIREMENTS**
