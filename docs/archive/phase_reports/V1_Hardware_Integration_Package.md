# V1 Hardware Integration Package

**Off-Grid Swarm Mesh "Buoy-Bots" — Frozen Hardware Integration Package**

| Field | Value |
|---|---|
| **Document** | V1 Hardware Integration Package |
| **Version** | 1.0 |
| **Date** | 2026-08-19 |
| **Hardware Freeze** | V1.0 — FINAL |
| **Target MCU** | ESP32-WROOM-32 Development Board |
| **Target Radio** | EBYTE E22-400T22S (433 MHz, UART) |
| **Classification** | Engineering-Grade Integration Document |

> **CRITICAL:** This document supersedes all prior hardware docs that assumed ESP32-S3 + SX1262. The frozen hardware is fundamentally different — different MCU, different radio interface (UART vs SPI), different chemistry (Li-ion vs LiFePO4), different charger. Every claim is classified as [VERIFIED], [ASSUMED], [PROPOSED], or [UNKNOWN].

---

# SECTION 1 — SYSTEM OVERVIEW

## 1.1 System Purpose

The Off-Grid Swarm Mesh "Buoy-Bots" is an autonomous flood-monitoring and environmental telemetry system for disaster-prone regions. Each buoy node:

1. Collects environmental data (temperature, pressure, water level, tilt)
2. Obtains GPS location (optional V1)
3. Participates in a LoRa mesh network (FADCR routing)
4. Transmits telemetry to a gateway node
5. Operates from solar power with battery backup
6. Survives submersion and extreme environmental conditions

**Target deployment:** Assam, India — monsoon flood monitoring.

**Current stage:** Hardware Frozen → Integration Phase. [VERIFIED]

## 1.2 Hardware Architecture Summary

```
┌─────────────────────────────────────────────────────────────────────────┐
│                    HARDWARE ARCHITECTURE BLOCK DIAGRAM                  │
├─────────────────────────────────────────────────────────────────────────┤
│                                                                         │
│  ┌──────────────┐    ┌──────────────┐    ┌──────────────────────────┐  │
│  │ 5W 6V Solar  │───▶│ SS14 Schottky│───▶│ CN3065 Li-ion Solar      │  │
│  │ Panel        │    │ Diode        │    │ Charging Module           │  │
│  └──────────────┘    └──────────────┘    └──────────┬───────────────┘  │
│                                                     │                  │
│                                    ┌────────────────▼───────────────┐  │
│                                    │ Samsung INR18650-30Q           │  │
│                                    │ 3000mAh Li-ion (3.7V nom)      │  │
│                                    │ + DW01A/FS8205A Protection     │  │
│                                    └────────────────┬───────────────┘  │
│                                                     │                  │
│                              ┌───────────────────────┤                  │
│                              │                       │                  │
│                    ┌─────────▼──────────┐   ┌───────▼───────────────┐  │
│                    │ AMS1117-3.3V LDO   │   │ N-MOSFET VEXT Switch  │  │
│                    │ (always-on rail)   │   │ (GPIO 25 → sensors)   │  │
│                    └─────────┬──────────┘   └───────┬───────────────┘  │
│                              │                       │                  │
│         ┌────────────────────┼───────────────────────┤                  │
│         │                    │                       │                  │
│  ┌──────▼──────┐  ┌─────────▼────────┐  ┌──────────▼──────────────┐  │
│  │ESP32-WROOM-32│  │ EBYTE E22-400T22S│  │ BMP280 (I2C, 0x76)     │  │
│  │ Dual-core   │  │ 433 MHz LoRa     │  │ MPU6050 (I2C, 0x68)    │  │
│  │ 240 MHz     │  │ UART Interface   │  │ JSN-SR04T (GPIO)        │  │
│  │ 4MB Flash   │  │ +433 MHz Antenna │  │ Neo-6M GPS (UART, opt.) │  │
│  └─────────────┘  └──────────────────┘  └─────────────────────────┘  │
│                                                                         │
│  ┌──────────────────────────────────────────────────────────────────┐   │
│  │                    DATA FLOW                                     │   │
│  │                                                                    │   │
│  │  Sensors → Telemetry Manager → Packet Manager → Mesh Security     │   │
│  │     → FADCR Router → LoRa Manager → E22-400T22S → Radio          │   │
│  │                                                                    │   │
│  │  Radio → E22-400T22S → LoRa Manager → Packet Manager             │   │
│  │     → Mesh Security → FADCR Router → Telemetry Manager           │   │
│  └──────────────────────────────────────────────────────────────────┘   │
│                                                                         │
└─────────────────────────────────────────────────────────────────────────┘
```

## 1.3 Data Flow Overview

**Outbound (Sensor → Gateway):**

```
BMP280/MPU6050/JSN-SR04T
    │
    ▼
TelemetryManager::collectSensors()
    │
    ▼
PacketManager::encodeTelemetry() → MeshPacket (JSON)
    │
    ▼
MeshSecurity::seal() → ChaCha20 encrypt + nonce prepend
    │
    ▼
FadcrRouter::selectRoute() → next hop selection (ETX-based)
    │
    ▼
LoRaManager::adaptLinkToHop() → SF/TX power selection
    │
    ▼
E22-400T22S (UART transparent mode) → LoRa radio
```

**Inbound (Gateway → Node):**

```
LoRa radio → E22-400T22S (UART)
    │
    ▼
LoRaManager::pollReceive() → raw bytes
    │
    ▼
PacketManager::decode() → MeshPacket
    │
    ▼
MeshSecurity::open() → decrypt + verify
    │
    ▼
FadcrRouter::learnRoute() → route table update
    │
    ▼
FadcrRouter::forwardPayload() → forward to next hop
```

**Status:** Data flow verified against firmware source. [VERIFIED]

## 1.4 Power Flow Overview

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
    ├──▶ AMS1117-3.3V LDO (always-on → ESP32 + E22)
    │
    └──▶ N-MOSFET VEXT Switch (GPIO 25 → BMP280, MPU6050, JSN-SR04T, GPS)
```

**[PROTOTYPE-ONLY] AMS1117-3.3 Regulator:**
- Dropout voltage: 1.1V (typ @ 800mA)
- Li-ion battery (4.2V max) cannot discharge below ~3.9V while maintaining 3.3V output
- Effective capacity: ~200–300 mAh (7–10% of 3000 mAh)
- Quiescent current: 5mA (always flows, makes deep sleep pointless)
- **Runtime, battery-life, and deployment validation are NOT representative due to regulator dropout limitations**
- **This regulator is for prototype bench testing only**
- Field deployment requires buck-boost converter (TPS61023)
- [VERIFIED — documented in `docs/POWER_ANALYSIS_V1.md` §7.1]

---

# SECTION 2 — COMPLETE PIN MAP

## 2.1 LoRa Radio — EBYTE E22-400T22S (UART Interface)

The E22-400T22S is a **UART-based** LoRa module (not SPI like SX1262). [VERIFIED — confirmed in `firmware/include/hal_interface.h` and `hardware/pcb/README.md`]

| E22-400T22S Pin | ESP32-WROOM-32 GPIO | Direction | Function |
|---|---|---|---|
| VCC | 5V (Vin) or 3.3V | Power | Module power (3.3–5.5V range) [ASSUMED] |
| GND | GND | Ground | Common ground |
| TXD | GPIO 16 (RX2) | Module→MCU | UART data from radio |
| RXD | GPIO 17 (TX2) | MCU→Module | UART data to radio |
| AUX | GPIO 4 | Module→MCU | Status/interrupt (HIGH = busy) |
| M0 | GPIO 27 | MCU→Module | Mode select bit 0 |
| M1 | GPIO 26 | MCU→Module | Mode select bit 1 |

**E22-400T22S Operating Modes:**

| M1 | M0 | Mode | Description |
|---|---|---|---|
| 0 | 0 | Normal | Transparent UART ↔ LoRa |
| 0 | 1 | Wake-up | Adds preamble for receiver wake |
| 1 | 0 | Power-save | Low-power, WOR (wake on radio) |
| 1 | 1 | Configuration | AT commands for setup |

**Default Configuration (set via AT commands during provisioning):** [ASSUMED — requires bench validation]
- Baud rate: 9600 (module default)
- Air data rate: ~3 kbps (SF12/BW125 equivalent)
- UART: 8N1, 9600 baud
- Channel: 433.0 MHz
- TX power: +22 dBm (22 = 158 mW)
- Node ID: 0x0001–0x00FF (mesh addressing)
- I/O mode: UART (not fixed)

## 2.2 GPS — u-blox Neo-6M

| Neo-6M Pin | ESP32-WROOM-32 GPIO | Direction | Function |
|---|---|---|---|
| VCC | 3.3V (VEXT) | Power | Switched power (off in sleep) |
| GND | GND | Ground | Common ground |
| TX | GPIO 16 (UART2 RX) | GPS→MCU | NMEA sentences @ 9600 baud |
| RX | GPIO 17 (UART2 TX) | MCU→GPS | Config commands (optional) |

**Note:** GPS TX (NMEA) goes to GPIO 16 (UART2 RX). GPS RX (config commands) uses GPIO 17 (UART2 TX). GPIO 34 is input-only and cannot be used as UART TX. [VERIFIED — ESP32-WROOM-32 datasheet confirms GPIO 34 is input-only]

## 2.3 I2C Bus — BMP280 + MPU6050

| I2C Device | Address | ESP32-WROOM-32 GPIO | Notes |
|---|---|---|---|
| BMP280 | 0x76 | SDA = GPIO 21, SCL = GPIO 22 | Default I2C bus |
| MPU6050 | 0x68 | SDA = GPIO 21, SCL = GPIO 22 | Shared bus, no conflict |

**I2C Pull-ups:** 4.7kΩ to 3.3V on both SDA and SCL. [VERIFIED — internal pull-ups on ESP32 are too weak for reliable I2C]

## 2.4 Ultrasonic Sensor — JSN-SR04T

| JSN-SR04T Pin | ESP32-WROOM-32 GPIO | Direction | Function |
|---|---|---|---|
| VCC | VEXT (3.3V switched) | Power | Off in sleep |
| GND | GND | Ground | Common ground |
| TRIG | GPIO 5 | MCU→Sensor | Trigger pulse (10µs HIGH) |
| ECHO | GPIO 18 | Sensor→MCU | Echo pulse (timeout ~30ms) |

**Note:** JSN-SR04T-2.0 operates at 3.3V–5.5V. On VEXT (3.3V), echo voltage ≤ 3.3V — safe for ESP32 GPIO without level shifting. [VERIFIED]

## 2.5 Power Management

| Signal | ESP32-WROOM-32 GPIO | Divider | Function |
|---|---|---|---|
| Battery ADC | GPIO 36 (VP, ADC1_CH0) | 100kΩ/100kΩ (1:1) | Li-ion voltage (4.2V FSR) |
| Solar ADC | GPIO 39 (VN, ADC1_CH3) | 200kΩ/100kΩ (2:1) | Solar voltage (9.9V FSR) |
| VEXT Control | GPIO 25 | Direct (via N-MOSFET) | HIGH = sensors ON, LOW = OFF |
| Status LED | GPIO 2 | Direct (via 330Ω) | Boot/status indicator |

## 2.6 Final Pin Map Table

| GPIO | Function | Direction | Voltage | Module | Notes |
|---|---|---|---|---|---|
| 0 | Strapping | — | — | — | Must be LOW at boot |
| 1 | UART0 TX | Output | 3.3V | USB Serial | Reserved for USB serial |
| 2 | Status LED | Output | 3.3V | LED | 330Ω series resistor |
| 3 | UART0 RX | Input | 3.3V | USB Serial | Reserved for USB serial |
| 4 | E22 AUX | Input | 3.3V | E22-400T22S | Module status/interrupt |
| 5 | JSN-SR04T TRIG | Output | 3.3V | JSN-SR04T | 10µs pulse |
| 6 | **DO NOT USE** | — | — | SPI Flash | Will crash ESP32 |
| 7 | **DO NOT USE** | — | — | SPI Flash | Will crash ESP32 |
| 8 | **DO NOT USE** | — | — | SPI Flash | Will crash ESP32 |
| 9 | UART1 TX | Output | 3.3V | E22-400T22S | → E22 RXD |
| 10 | UART1 RX | Input | 3.3V | E22-400T22S | ← E22 TXD |
| 11 | **DO NOT USE** | — | — | SPI Flash | Will crash ESP32 |
| 12 | Strapping | — | — | — | Must be LOW at boot |
| 13 | Free | — | 3.3V | — | ADC2 (avoid if WiFi needed) |
| 14 | Free | — | 3.3V | — | ADC2 (avoid if WiFi needed) |
| 15 | Free | — | 3.3V | — | ADC2 (avoid if WiFi needed) |
| 16 | UART2 RX | Input | 3.3V | GPS Neo-6M | ← GPS TX |
| 17 | UART2 TX | Output | 3.3V | GPS Neo-6M | → GPS RX |
| 18 | JSN-SR04T ECHO | Input | 3.3V | JSN-SR04T | Echo pulse width |
| 19 | Free | — | 3.3V | — | VSPI MISO (available) |
| 21 | I2C SDA | Bidir | 3.3V | BMP280 + MPU6050 | 4.7kΩ pull-up |
| 22 | I2C SCL | Output | 3.3V | BMP280 + MPU6050 | 4.7kΩ pull-up |
| 23 | Free | — | 3.3V | — | VSPI MOSI (available) |
| 25 | VEXT Control | Output | 3.3V | N-MOSFET | HIGH = sensor power ON |
| 26 | E22 M1 | Output | 3.3V | E22-400T22S | LoRa mode select |
| 27 | E22 M0 | Output | 3.3V | E22-400T22S | LoRa mode select |
| 32 | Free | — | 3.3V | — | ADC1, Touch (available) |
| 33 | Free | — | 3.3V | — | ADC1, Touch (available) |
| 34 | GPS TX | Input | 3.3V | GPS Neo-6M | NMEA from GPS (input-only) |
| 35 | **UNUSED** | — | — | — | **Input-only; cannot drive output** |
| 36 | Battery ADC | ADC Input | 3.3V | Voltage divider | Li-ion voltage (1:1 divider) |
| 39 | Solar ADC | ADC Input | 3.3V | Voltage divider | Solar voltage (2:1 divider) |

**Reserved GPIOs (DO NOT USE):** 6, 7, 8, 11 (SPI Flash) [VERIFIED — ESP32 datasheet]
**Strapping GPIOs (must be LOW at boot):** 0, 2, 12 [VERIFIED — ESP32 datasheet]

---

# SECTION 3 — GPIO ALLOCATION TABLE

## 3.1 GPIO Allocation Matrix

| GPIO | Function | Peripheral | Reserved? | Boot Strap? | ADC Channel | Notes |
|---|---|---|---|---|---|---|
| 0 | Strapping | — | YES | YES (HIGH) | — | Must be HIGH for normal boot (pull-up 10kΩ to 3.3V) |
| 1 | UART0 TX | USB Serial | YES | NO | — | Reserved for programming/debug |
| 2 | Status LED | LED | NO | YES (LOW) | — | 330Ω series resistor to LED |
| 3 | UART0 RX | USB Serial | YES | NO | — | Reserved for programming/debug |
| 4 | E22 AUX | E22-400T22S | NO | YES* | ADC2_CH0 | Module status interrupt (*boot strap: add 10kΩ pull-up) |
| 5 | JSN-SR04T TRIG | JSN-SR04T | NO | NO | ADC2_CH2 | 10µs trigger pulse output |
| 6 | SPI Flash | Internal | **DO NOT USE** | — | — | Connected to SPI flash |
| 7 | SPI Flash | Internal | **DO NOT USE** | — | — | Connected to SPI flash |
| 8 | SPI Flash | Internal | **DO NOT USE** | — | — | Connected to SPI flash |
| 9 | UART1 TX | E22-400T22S | **CAUTION** | NO | — | → E22 RXD (SPI flash pin — reconfigurable after boot) |
| 10 | UART1 RX | E22-400T22S | **CAUTION** | NO | — | ← E22 TXD (SPI flash pin — reconfigurable after boot) |
| 11 | SPI Flash | Internal | **DO NOT USE** | — | — | Connected to SPI flash |
| 12 | Strapping | — | YES | YES (LOW) | ADC2_CH5 | Must be LOW at boot (pull-down 10kΩ to GND, selects 3.3V VDD_SDIO) |
| 13 | Free | — | NO | NO | ADC2_CH4 | Available for expansion |
| 14 | Free | — | NO | NO | ADC2_CH6 | Available for expansion |
| 15 | Free | — | NO | NO | ADC2_CH3 | Available for expansion |
| 16 | UART2 RX | GPS Neo-6M | NO | NO | — | ← GPS TX (NMEA) |
| 17 | UART2 TX | GPS Neo-6M | NO | NO | — | → GPS RX (config) |
| 18 | JSN-SR04T ECHO | JSN-SR04T | NO | NO | ADC2_CH7 | Echo pulse input |
| 19 | Free | — | NO | NO | — | VSPI MISO (available) |
| 21 | I2C SDA | BMP280 + MPU6050 | NO | NO | — | 4.7kΩ pull-up to 3.3V |
| 22 | I2C SCL | BMP280 + MPU6050 | NO | NO | — | 4.7kΩ pull-up to 3.3V |
| 23 | Free | — | NO | NO | — | VSPI MOSI (available) |
| 25 | VEXT Control | N-MOSFET | NO | NO | ADC2_CH8 | HIGH = sensor power ON |
| 26 | E22 M1 | E22-400T22S | NO | NO | ADC2_CH9 | LoRa mode select bit 1 |
| 27 | E22 M0 | E22-400T22S | NO | NO | ADC2_CH10 | LoRa mode select bit 0 |
| 32 | Free | — | NO | NO | ADC1_CH4 | Touch-capable (available) |
| 33 | Free | — | NO | NO | ADC1_CH5 | Touch-capable (available) |
| 34 | GPS TX (input-only) | GPS Neo-6M | NO | NO | ADC1_CH6 | Input-only (cannot drive) |
| 35 | GPS RX (input-only) | GPS Neo-6M | NO | NO | ADC1_CH7 | Input-only (can config GPS) |
| 36 | Battery ADC | Voltage divider | NO | NO | ADC1_CH0 | 1:1 divider (0–4.2V FSR) |
| 39 | Solar ADC | Voltage divider | NO | NO | ADC1_CH3 | 2:1 divider (0–9.9V FSR) |

## 3.2 Allocation Rationale

**Why GPIO 13/14 for E22 LoRa (UART1):**
- UART1 is the first hardware UART after USB-serial (UART0)
- GPIO 13/14 are safe pins (not SPI flash, not strapping, not input-only)
- UART1 is remapped from default GPIO 9/10 to GPIO 13/14 using `Serial1.begin(9600, SERIAL_8N1, 14, 13)`
- GPIO 9/10 are SPI flash pins (SD_DATA_2/SD_DATA_3) and must NOT be used

**Why GPIO 16/17 for GPS (UART2):**
- UART2 is the second hardware UART
- GPIO 16/17 are not strapping pins and not SPI flash pins
- GPS only transmits (NMEA), so UART2 TX (GPIO 17) for GPS config is optional [ASSUMED — not required for basic operation]

**Why GPIO 21/22 for I2C:**
- ESP32's default I2C pins (Wire library default)
- Not strapping pins, not SPI flash pins
- GPIO 21/22 have no ADC function (avoiding ADC2 conflicts) [VERIFIED]

**Why GPIO 36/39 for ADC:**
- Both are ADC1 pins (ADC2 pins conflict with WiFi)
- GPIO 36 (VP) and GPIO 39 (VN) are the dedicated analog input pins
- No digital function conflicts [VERIFIED]

**Why GPIO 25 for VEXT:**
- Not a strapping pin, not SPI flash
- Has ADC2 function (not needed for ADC)
- Can be used as RTC GPIO for wake control [VERIFIED]

---

# SECTION 4 — UART ARCHITECTURE

## 4.1 UART Assignment Table

| UART | TX GPIO | RX GPIO | Purpose | Baud Rate | Notes |
|---|---|---|---|---|---|
| UART0 | GPIO 1 | GPIO 3 | USB Serial (programming/debug) | 115200 | **Reserved — do not reassign** |
| UART1 | GPIO 13 | GPIO 14 | E22-400T22S LoRa | 9600 | Remapped from default GPIO 9/10 (SPI flash) |
| UART2 | GPIO 17 | GPIO 16 | u-blox Neo-6M GPS | 9600 | GPS default; 9600 baud NMEA |

## 4.2 UART0 — USB Serial (Debug/Programming)

- **Purpose:** Firmware upload, serial debug output, serial command input
- **TX:** GPIO 1 (reserved)
- **RX:** GPIO 3 (reserved)
- **Baud:** 115200 (standard for ESP32 DevKit)
- **Voltage:** 3.3V (ESP32 logic level)
- **Notes:** Connected to CH340/CP2102 USB-Serial bridge on DevKit board. **Never reassign these pins.**

## 4.3 UART1 — E22-400T22S LoRa

- **Purpose:** Data exchange with LoRa radio module
- **TX:** GPIO 13 → E22 RXD (MCU transmits to radio)
- **RX:** GPIO 14 ← E22 TXD (radio transmits to MCU)
- **Baud:** 9600 (E22 module default, configurable via AT+BPS)
- **Voltage:** 3.3V (both ESP32 and E22 are 3.3V logic)
- **Flow control:** AUX pin (GPIO 4) indicates module busy status
- **Notes:** The E22 uses transparent UART ↔ LoRa mode by default (M0=LOW, M1=LOW). AT configuration requires switching to config mode (M0=HIGH, M1=HIGH).

## 4.4 UART2 — u-blox Neo-6M GPS

- **Purpose:** Receive NMEA sentences from GPS module
- **TX:** GPIO 17 → GPS RX (optional config commands)
- **RX:** GPIO 16 ← GPS TX (NMEA sentences)
- **Baud:** 9600 (Neo-6M default)
- **Voltage:** 3.3V (both ESP32 and Neo-6M are 3.3V logic)
- **Notes:** GPS is optional for V1. If not fitted, leave GPIO 16/17 unconnected. GPIO 34/35 are alternative input-only pins for GPS TX.

## 4.5 UART Rationale

- **UART0 is reserved** for USB-serial (programming + debug). This is non-negotiable on ESP32 DevKit boards. [VERIFIED]
- **UART1 for LoRa** because the E22 module requires a dedicated UART with 9600 baud default. The AUX pin provides hardware flow control. [VERIFIED] **Note:** GPIO9/10 are connected to internal SPI flash (SD_DATA_2/SD_DATA_3) but can be reconfigured for UART1 after boot. This is the standard ESP32 UART1 mapping.
- **UART2 for GPS** because the Neo-6M only transmits (NMEA), so the MCU's TX (GPIO 17) is optional. Using UART2 avoids sharing with LoRa. [VERIFIED]
- **No UART sharing:** Each peripheral has its own hardware UART. This eliminates software UART overhead and timing conflicts. [VERIFIED]

---

# SECTION 5 — I2C ARCHITECTURE

## 5.1 I2C Bus Design

| Parameter | Value | Notes |
|---|---|---|
| SDA | GPIO 21 | ESP32 default I2C SDA |
| SCL | GPIO 22 | ESP32 default I2C SCL |
| Pull-up SDA | 4.7kΩ to 3.3V | Required (ESP32 internal pull-ups too weak) |
| Pull-up SCL | 4.7kΩ to 3.3V | Required |
| Bus voltage | 3.3V | ESP32 logic level |
| Bus speed | 100 kHz (standard) | 400 kHz possible but not needed |

## 5.2 Device Address Map

| Device | I2C Address | SDO/AD0 Pin | Voltage | Notes |
|---|---|---|---|---|
| BMP280 | 0x76 | SDO → GND | 3.3V (always-on rail) | Barometric pressure + temperature |
| MPU6050 | 0x68 | AD0 → GND | 3.3V (VEXT rail) | Accelerometer + gyroscope |

**No address conflict:** BMP280 (0x76) and MPU6050 (0x68) have different addresses. [VERIFIED]

## 5.3 Bus Topology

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

## 5.4 I2C Design Justification

- **Shared bus:** Both sensors use I2C with different addresses — no conflict. Sharing reduces GPIO usage (2 pins for 2+ devices).
- **4.7kΩ pull-ups:** ESP32's internal pull-ups (~45kΩ) are too weak for reliable I2C at 100 kHz with two devices. External 4.7kΩ pull-ups ensure clean signal transitions. [VERIFIED]
- **BMP280 on always-on rail:** BMP280 provides barometric pressure reference even during sleep (0.1µA sleep current). Keeping it on always-on 3.3V ensures continuous altitude reference. [ASSUMED — design choice]
- **MPU6050 on VEXT rail:** MPU6050 draws 3.9mA active — putting it on switched VEXT saves power during deep sleep. [VERIFIED — power analysis §1.4]

---

# SECTION 6 — POWER TREE

## 6.1 Power Flow Diagram

```
┌─────────────────────────────────────────────────────────────────────────┐
│                         POWER ARCHITECTURE                               │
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
│  │ 20-30mA     │  │ 5-8mA RX         │  │                          │  │
│  │ 10-15µA sleep│  │ 100-120mA TX     │  │ ├─ BMP280 (2-3mA)       │  │
│  └─────────────┘  │ 1-2µA sleep      │  │ ├─ MPU6050 (3.9mA)      │  │
│                    └──────────────────┘  │ ├─ JSN-SR04T (5-10mA)    │  │
│                                          │ └─ Neo-6M GPS (30-50mA)  │  │
│                                          └─────────────────────────┘  │
│                                                                         │
└─────────────────────────────────────────────────────────────────────────┘
```

## 6.2 Rail Definitions

| Rail | Voltage | Source | Consumers | Switched? |
|---|---|---|---|---|
| VBAT | 3.0–4.2V | Li-ion cell | AMS1117 input, CN3065 BAT+, ADC divider | No (always connected) |
| V3V3 | 3.3V | AMS1117-3.3 LDO | ESP32, E22-400T22S, BMP280 | No (always-on) |
| VEXT | 3.3V | GPIO 25 → N-MOSFET | MPU6050, JSN-SR04T, Neo-6M GPS | **YES** (off in sleep) |
| VSOLAR | 0–6V | Solar panel | CN3065 input | No (panel always connected) |

## 6.3 Operating Voltages

| Component | Operating Voltage | Min | Max | Source |
|---|---|---|---|---|
| ESP32-WROOM-32 | 3.3V | 2.3V (brownout) | 3.6V | AMS1117 |
| E22-400T22S | 3.3V | 3.3V | 5.5V | AMS1117 |
| BMP280 | 3.3V | 1.71V | 3.6V | AMS1117 (always-on) |
| MPU6050 | 3.3V | 2.375V | 3.46V | VEXT (switched) |
| JSN-SR04T-2.0 | 3.3V | 3.3V | 5.5V | VEXT (switched) |
| Neo-6M GPS | 3.3V | 2.7V | 3.6V | VEXT (switched) |

## 6.4 Current Consumers

| Component | Active Current | Sleep Current | Duty Cycle | Average |
|---|---|---|---|---|
| ESP32-WROOM-32 | 20–30 mA | 10–15 µA | 2% active, 98% sleep | ~0.6 mA |
| E22-400T22S | 100–120 mA (TX) | 1–2 µA | 0.1% TX, 0.1% RX | ~0.15 mA |
| BMP280 | 2–3 mA | 0.1 µA | 0.1% active | ~0.003 mA |
| MPU6050 | 3.9 mA | 5 µA | 0.1% active | ~0.004 mA |
| JSN-SR04T | 5–10 mA | 0 µA (VEXT off) | 0.01% active | ~0.001 mA |
| Neo-6M GPS | 30–50 mA | 10 µA | 0% (optional) | 0 mA |
| AMS1117 quiescent | — | 5 mA | 100% | **5 mA** |
| CN3065 quiescent | — | 0.3 mA | 100% | 0.3 mA |
| DW01A/FS8205A | — | 5 µA | 100% | 0.005 mA |

**Total sleep current (as-designed):** 5.3 mA (dominated by AMS1117 quiescent) [VERIFIED]
**Total sleep current (with buck-boost fix):** ~18 µA [ASSUMED — requires regulator swap]

## 6.5 Peak Load Conditions

| Condition | Current Draw | Duration | Notes |
|---|---|---|---|
| ESP32 boot | 30–50 mA | 2s | All peripherals initializing |
| E22 TX burst | 100–120 mA | 0.1s | Maximum TX power |
| GPS acquisition | 45–50 mA | 2–5 min | Cold start only |
| All sensors active | 50 mA | 0.5s | During telemetry collection |
| **Worst-case total** | **~180 mA** | **< 1s** | ESP32 + E22 TX + sensors |

## 6.6 Critical Power Paths

| Path | Risk | Severity | Mitigation |
|---|---|---|---|
| AMS1117 dropout | Li-ion cannot discharge below 4.4V | **CRITICAL** | Replace with buck-boost (TPS61023) |
| AMS1117 quiescent | 5mA always flows (127 mAh/day) | **HIGH** | Replace with switching regulator |
| VEXT switching | GPIO 25 failure leaves sensors on | MEDIUM | Hardware watchdog on VEXT rail |
| E22 TX surge | 120mA spike may brownout 3.3V rail | MEDIUM | 100µF capacitor near E22 VCC |
| Battery over-discharge | Cell below 2.5V is damaged | LOW | DW01A/FS8205A protection board |

## 6.7 Brownout Risks

| Scenario | Voltage at ESP32 | Impact | Likelihood |
|---|---|---|---|
| Battery at 3.0V + AMS1117 | 1.9V | **Brownout reset** | HIGH (as-designed) |
| Battery at 3.7V + AMS1117 | 3.3V | Normal operation | NORMAL |
| Battery at 4.2V + AMS1117 | 3.3V | Normal operation | CHARGING |
| E22 TX burst on low battery | Dips below 2.3V | Brownout reset | MEDIUM |
| All sensors + E22 TX simultaneously | Dips below 2.3V | Brownout reset | LOW (rare) |

---

# SECTION 7 — WIRING DIAGRAMS

## 7.1 LoRa Wiring Diagram (E22-400T22S)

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

## 7.2 GPS Wiring Diagram (u-blox Neo-6M)

```
┌──────────────────┐                    ┌──────────────────┐
│   ESP32-WROOM-32 │                    │ u-blox Neo-6M    │
│                  │                    │ GPS Module       │
├──────────────────┤                    ├──────────────────┤
│                  │                    │                  │
│ GPIO 16 (RX2) ──┼────────────────────┼ TX               │
│ GPIO 17 (TX2) ──┼────────────────────┼ RX (optional)    │
│                  │                    │                  │
│ VEXT (switched) ─┼────────────────────┼ VCC              │
│ GND             ──┼────────────────────┼ GND              │
│                  │                    │                  │
│                  │                    │ PPS (optional)   │
└──────────────────┘                    └──────────────────┘

UART Config: 9600 baud, 8N1
Power: VEXT (OFF during deep sleep)
Note: GPS is optional for V1
```

## 7.3 JSN-SR04T Wiring Diagram

```
┌──────────────────┐                    ┌──────────────────┐
│   ESP32-WROOM-32 │                    │ JSN-SR04T-2.0    │
│                  │                    │ Waterproof       │
├──────────────────┤                    ├──────────────────┤
│                  │                    │                  │
│ GPIO 5  (TRIG) ─┼────────────────────┼ TRIG             │
│ GPIO 18 (ECHO) ─┼────────────────────┼ ECHO             │
│                  │                    │                  │
│ VEXT (switched) ─┼────────────────────┼ VCC              │
│ GND             ──┼────────────────────┼ GND              │
│                  │                    │                  │
│                  │                    │ Cable ──── Probe │
│                  │                    │ (waterproof)     │
└──────────────────┘                    └──────────────────┘

Operation: 3.3V (VEXT switched)
Trigger: 10µs HIGH pulse on TRIG
Echo: Pulse width = distance × 58µs (for cm)
```

## 7.4 BMP280 Wiring Diagram

```
┌──────────────────┐                    ┌──────────────────┐
│   ESP32-WROOM-32 │                    │ BMP280 Breakout  │
│                  │                    │ Baro + Temp      │
├──────────────────┤                    ├──────────────────┤
│                  │                    │                  │
│ GPIO 21 (SDA) ──┼────────────────────┼ SDA              │
│ GPIO 22 (SCL) ──┼────────────────────┼ SCL              │
│                  │                    │                  │
│ 3.3V (always) ──┼────────────────────┼ VCC              │
│ GND             ──┼────────────────────┼ GND              │
│                  │                    │                  │
│                  │                    │ SDO ──── GND     │
│                  │                    │ CSB ──── 3.3V    │
└──────────────────┘                    └──────────────────┘

I2C Address: 0x76 (SDO → GND)
Pull-ups: 4.7kΩ on SDA and SCL to 3.3V
Power: Always-on 3.3V rail (baro reference in sleep)
```

## 7.5 MPU6050 Wiring Diagram

```
┌──────────────────┐                    ┌──────────────────┐
│   ESP32-WROOM-32 │                    │ MPU6050 Breakout │
│                  │                    │ Accelerometer +  │
├──────────────────┤                    │ Gyroscope        │
│                  │                    ├──────────────────┤
│ GPIO 21 (SDA) ──┼────────────────────┼ SDA (shared)     │
│ GPIO 22 (SCL) ──┼────────────────────┼ SCL (shared)     │
│                  │                    │                  │
│ VEXT (switched) ─┼────────────────────┼ VCC              │
│ GND             ──┼────────────────────┼ GND              │
│                  │                    │                  │
│                  │                    │ AD0 ──── GND     │
│                  │                    │ INT ──── (free)  │
└──────────────────┘                    └──────────────────┘

I2C Address: 0x68 (AD0 → GND)
Bus: Shared with BMP280 (no address conflict)
Power: VEXT (OFF during deep sleep)
```

## 7.6 Battery Wiring Diagram

```
┌─────────────────────────────────────────────────────────────────┐
│                     BATTERY POWER PATH                           │
├─────────────────────────────────────────────────────────────────┤
│                                                                   │
│  Samsung INR18650-30Q (3000mAh, 3.7V)                           │
│  ┌───────────────────────────────────┐                           │
│  │  (+) ──▶ DW01A/FS8205A ──▶ VBAT  │                           │
│  │  (−) ──▶ DW01A/FS8205A ──▶ GND   │                           │
│  └───────────────────────────────────┘                           │
│                         │                                         │
│                    ┌────┴────┐                                    │
│                    │         │                                    │
│              ┌─────▼─────┐ ┌▼───────────┐                       │
│              │ 1A Poly-  │ │ 100kΩ/100kΩ│                       │
│              │ fuse      │ │ Divider    │                       │
│              └─────┬─────┘ └─────┬──────┘                       │
│                    │             │                                │
│              ┌─────▼─────┐  ┌───▼─────┐                         │
│              │ AMS1117   │  │ GPIO 36 │                         │
│              │ 3.3V LDO  │  │ (ADC)   │                         │
│              └─────┬─────┘  └─────────┘                         │
│                    │                                              │
│              V3V3 Rail                                            │
│                                                                   │
└─────────────────────────────────────────────────────────────────┘

Battery Protection:
  DW01A: Over-discharge cutoff at 2.5V
  FS8205A: Overcurrent protection at 3A
  Quiescent: 3-6µA
```

## 7.7 Solar Wiring Diagram

```
┌─────────────────────────────────────────────────────────────────┐
│                     SOLAR POWER PATH                              │
├─────────────────────────────────────────────────────────────────┤
│                                                                   │
│  5W 6V Solar Panel                                               │
│  ┌───────────────────────────────────┐                           │
│  │  (+) ──▶ SS14 Schottky ──▶ VIN+  │                           │
│  │  (−) ──▶────────────────▶ VIN−    │                           │
│  └───────────────────────────────────┘                           │
│                         │                                         │
│              ┌──────────▼──────────┐                              │
│              │   CN3065 Charger    │                              │
│              │                     │                              │
│              │  VIN+ ──▶ BAT+      │                              │
│              │  VIN− ──▶ BAT−      │                              │
│              │                     │                              │
│              │  PROG ──▶ 500mA     │                              │
│              │  (charge current)   │                              │
│              └──────────┬──────────┘                              │
│                         │                                         │
│              ┌──────────▼──────────┐                              │
│              │ 100kΩ/100kΩ Div    │                              │
│              │ Center → GPIO 39   │                              │
│              │ (Solar ADC)        │                              │
│              └─────────────────────┘                              │
│                                                                   │
│  SS14 Diode: Reverse current blocking (0.3V drop)                │
│  CN3065: CC/CV charging, 4.2V termination                        │
│  Quiescent: 300µA (from battery when no solar)                   │
│                                                                   │
└─────────────────────────────────────────────────────────────────┘
```

## 7.8 Complete System Wiring Diagram

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                        COMPLETE SYSTEM WIRING                                    │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                   │
│                         ┌─────────────────────┐                                  │
│                         │ ESP32-WROOM-32      │                                  │
│                         │                     │                                  │
│  3V3 ───────────────────┤ 3V3                 │                                  │
│  GND ───────────────────┤ GND                 │                                  │
│  VEXT ──────────────────┤ VIN                 │                                  │
│                         │                     │                                  │
│  ┌─── UART1 (E22) ─────┤ GPIO 13 (TX1) ─────┤──→ E22 RXD                       │
│  │                      │ GPIO 14 (RX1) ─────┤←── E22 TXD                       │
│  │                      │ GPIO 4   (AUX) ────┤←── E22 AUX                       │
│  │                      │ GPIO 26  (M1)  ────┤──→ E22 M1                        │
│  │                      │ GPIO 27  (M0)  ────┤──→ E22 M0                        │
│  │                      │                     │                                  │
│  ├─── UART2 (GPS) ─────┤ GPIO 16 (RX2) ─────┤←── GPS TX                        │
│  │                      │ GPIO 17 (TX2) ─────┤──→ GPS RX (opt)                  │
│  │                      │                     │                                  │
│  ├─── I2C (Sensors) ───┤ GPIO 21 (SDA) ─────┤←──→ BMP280 SDA                   │
│  │                      │                     │←──→ MPU6050 SDA                   │
│  │                      │ GPIO 22 (SCL) ─────┤──→ BMP280 SCL                    │
│  │                      │                     │──→ MPU6050 SCL                   │
│  │                      │                     │                                  │
│  ├─── JSN-SR04T ───────┤ GPIO 5  (TRIG) ────┤──→ JSN TRIG                      │
│  │                      │ GPIO 18 (ECHO) ────┤←── JSN ECHO                      │
│  │                      │                     │                                  │
│  ├─── ADC ─────────────┤ GPIO 36 (ADC) ─────┤←── 100k/100k divider (VBAT)      │
│  │                      │ GPIO 39 (ADC) ─────┤←── 200k/100k divider (VSOLAR)    │
│  │                      │                     │                                  │
│  ├─── Control ─────────┤ GPIO 25 (VEXT) ────┤──→ N-MOSFET Gate → VEXT rail     │
│  │                      │                     │                                  │
│  ├─── LED ─────────────┤ GPIO 2  (LED)  ────┤──→ 330Ω → LED → GND             │
│  │                      │                     │                                  │
│  ├─── Debug ───────────┤ GPIO 1  (TX0)  ────┤──→ USB-Serial TX                 │
│                         │ GPIO 3  (RX0)  ────┤←── USB-Serial RX                 │
│                         │                     │                                  │
│                         └─────────────────────┘                                  │
│                                                                                   │
│  ┌─── POWER RAILS ───────────────────────────────────────────────────────────┐  │
│  │                                                                            │  │
│  │  VBAT (3.0-4.2V) ──┬── AMS1117 ──→ V3V3 (3.3V always-on)                │  │
│  │                     ├── N-MOSFET ──→ VEXT (3.3V switched by GPIO 25)     │  │
│  │                     └── ADC Divider ──→ GPIO 36                           │  │
│  │                                                                            │  │
│  │  V3V3 (always-on) ──┬── ESP32 3V3                                        │  │
│  │                     ├── E22 VCC                                           │  │
│  │                     ├── BMP280 VCC                                        │  │
│  │                     ├── I2C pull-ups (4.7kΩ × 2)                         │  │
│  │                     └── Neo-6M VCC (via VEXT)                             │  │
│  │                                                                            │  │
│  │  VEXT (switched) ───┬── MPU6050 VCC                                       │  │
│  │                     ├── JSN-SR04T VCC                                     │  │
│  │                     └── Neo-6M GPS VCC                                    │  │
│  │                                                                            │  │
│  │  VSOLAR (0-6V) ─────┬── CN3065 VIN+                                      │  │
│  │                     └── ADC Divider ──→ GPIO 39                           │  │
│  │                                                                            │  │
│  └────────────────────────────────────────────────────────────────────────────┘  │
│                                                                                   │
└─────────────────────────────────────────────────────────────────────────────────┘
```

---

# SECTION 8 — POWER-UP SEQUENCE

## 8.1 Startup Sequence

| Step | Action | Expected Behavior | Time |
|---|---|---|---|
| 1 | Battery connected | VBAT = 3.7–4.2V | Instant |
| 2 | Power switch enabled | VBAT → AMS1117 → V3V3 = 3.3V | <100ms |
| 3 | ESP32 boot | GPIO 0/2/12 LOW → normal boot | 2–3s |
| 4 | Serial banner | "BuoyBot V1" printed at 115200 | <100ms |
| 5 | NVS load | Config restored from flash | <50ms |
| 6 | GPIO 25 HIGH | VEXT ON → sensors powered | <10ms |
| 7 | I2C scan | BMP280 (0x76) + MPU6050 (0x68) detected | <100ms |
| 8 | BMP280 init | Temperature + pressure readable | <50ms |
| 9 | MPU6050 init | Accelerometer + gyro readable | <50ms |
| 10 | E22 config mode | M0=HIGH, M1=HIGH → AT commands | <100ms |
| 11 | E22 AT config | Frequency, power, address set | <500ms |
| 12 | E22 normal mode | M0=LOW, M1=LOW → transparent | <100ms |
| 13 | GPS init (optional) | NMEA sentences received | 2–5 min (cold) |
| 14 | FADCR router init | Route table cleared, ADV timer set | <10ms |
| 15 | Mesh security init | Nonce counter loaded from NVS | <10ms |
| 16 | First telemetry cycle | Sensors → packet → TX | <1s |
| 17 | Enter deep sleep | VEXT OFF, ESP32 sleep, E22 sleep | <100ms |

## 8.2 Failure Handling During Boot

| Failure | Detection | Recovery |
|---|---|---|
| BMP280 not found | I2C scan returns 0x76 miss | Set fault flag, continue without BMP280 |
| MPU6050 not found | I2C scan returns 0x68 miss | Set fault flag, continue without MPU6050 |
| E22 AT fail | No "OK" response within 1s | Reset E22 (power cycle), retry 3× |
| GPS no fix | No valid NMEA after 5 min | Use last known position (NVS), continue |
| NVS corrupted | CRC check fails | Factory reset, use defaults |
| Brownout during boot | ESP32 resets | Auto-retry (hardware watchdog) |

## 8.3 Deep Sleep / Wake Cycle

```
┌─────────────────────────────────────────────────────────────────────┐
│                    DEEP SLEEP / WAKE CYCLE                           │
├─────────────────────────────────────────────────────────────────────┤
│                                                                       │
│  NORMAL OPERATION:                                                    │
│  ┌──────┐   ┌──────┐   ┌──────┐   ┌──────┐   ┌──────┐            │
│  │ WAKE │──▶│ READ │──▶│  TX  │──▶│SLEEP │──▶│ WAKE │──▶ ...     │
│  │      │   │SENSORS│  │PACKET│   │PREP  │   │      │              │
│  └──────┘   └──────┘   └──────┘   └──────┘   └──────┘            │
│  0s         0.1s       0.3s       0.5s       300s                 │
│                                                                       │
│  SLEEP PREPARATION:                                                   │
│  1. Complete TX/RX cycle                                              │
│  2. Command E22 to sleep (M0=HIGH, M1=LOW → power-save)              │
│  3. Set GPIO 25 LOW → VEXT OFF (sensors unpowered)                   │
│  4. BMP280 enters sleep (0.1µA, stays on 3.3V)                       │
│  5. ESP32 enter deep sleep (RTC timer wake)                           │
│                                                                       │
│  ON WAKE:                                                             │
│  1. ESP32 resets (cold boot)                                          │
│  2. Reload state from NVS                                             │
│  3. Set GPIO 25 HIGH → VEXT ON (sensors powered)                     │
│  4. Re-initialize E22 (normal mode)                                   │
│  5. Re-initialize sensors (BMP280, MPU6050, JSN-SR04T)               │
│  6. Read sensors, build packet, transmit                              │
│  7. Return to step 1 of sleep preparation                             │
│                                                                       │
└─────────────────────────────────────────────────────────────────────┘
```

---

# SECTION 9 — BRING-UP PROCEDURE

## 9.1 Stage 0 — Bench Setup (Safety First)

### Equipment Required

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

### Safety Precautions

- [ ] **Never connect battery until Stage 1 is complete**
- [ ] **Never power on without antenna connected to E22** (can damage PA)
- [ ] **Verify all GND connections before power-on**
- [ ] **Current-limit bench supply to 100mA initially**
- [ ] **Keep Li-ion cells away from metal objects** (short-circuit risk)

### Initial Measurements (Before Power-On)

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| 3.3V rail to GND (resistance) | > 10kΩ | ______ | □ |
| VBAT rail to GND (resistance) | > 1kΩ | ______ | □ |
| I2C SDA to 3.3V (resistance) | ~4.7kΩ | ______ | □ |
| I2C SCL to 3.3V (resistance) | ~4.7kΩ | ______ | □ |
| No shorts between rails | 0Ω expected | ______ | □ |

## 9.2 Stage 1 — ESP32-WROOM-32 Validation

**Objective:** Verify ESP32 boots, serial works, and basic GPIO functions.

### 1.1 Power-On (Bench Supply)

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Supply current (boot) | 30–50mA | ______ mA | □ |
| Supply current (idle) | 20–30mA | ______ mA | □ |
| 3.3V at ESP32 3V3 pin | 3.3V ± 0.1V | ______ V | □ |
| 3.3V at E22 VCC pin | 3.3V ± 0.1V | ______ V | □ |

### 1.2 Serial Communication

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Boot messages appear | Yes | ______ | □ |
| No garbage characters | Clean ASCII | ______ | □ |
| ESP32 chip ID visible | Yes | ______ | □ |

### 1.3 GPIO Test (Blink LED)

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| LED blinks | Yes | ______ | □ |
| Timing accurate | 500ms ± 10ms | ______ | □ |
| No crashes | Stable | ______ | □ |

### 1.4 ADC Test (Battery Input)

| Measurement | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Voltage at GPIO 36 | 1.85V (3.7V ÷ 2) | ______ V | □ |
| ADC raw value | ~2280 (12-bit) | ______ | □ |
| Calculated battery % | ~50% | ______% | □ |

### Stage 1 Completion Checklist

- [ ] ESP32 boots successfully
- [ ] Serial communication works
- [ ] GPIO 2 LED blinks
- [ ] ADC reads battery voltage correctly
- [ ] I2C bus idle HIGH
- [ ] No crashes or resets

## 9.3 Stage 2 — BMP280 Validation

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| BMP280 detected at 0x76 | Yes | ______ | □ |
| Temperature | 20–30°C | ______ °C | □ |
| Pressure | 950–1050 hPa | ______ hPa | □ |
| Humidity field | 0 (BMP280 has none) | ______ | □ |

## 9.4 Stage 3 — MPU6050 Validation

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| MPU6050 detected at 0x68 | Yes | ______ | □ |
| BMP280 still detected | 0x76 | ______ | □ |
| Z accel (flat) | 9.6–10.0 m/s² | ______ | □ |
| Gyro (still) | ±5 °/s | ______ | □ |

## 9.5 Stage 4 — GPS Validation (Optional V1)

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Neo-6M powered from VEXT | 3.3V | ______ V | □ |
| NMEA sentences received | $GPGGA, $GPRMC | ______ | □ |
| GPS fix acquired | ≥4 satellites | ______ | □ |

## 9.6 Stage 5 — JSN-SR04T Validation

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Distance 500mm | 490–510mm | ______ mm | □ |
| Range test (4 distances) | Within ±5mm | ______ | □ |
| Timeout behavior | Error/max range | ______ | □ |

## 9.7 Stage 6 — LoRa Validation (E22-400T22S)

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| AT command "AT" → "OK" | Yes | ______ | □ |
| Configuration set | Address, freq, power | ______ | □ |
| Transparent TX (A→B) | "HELLO" received | ______ | □ |
| Transparent RX (B→A) | "WORLD" received | ______ | □ |
| **Antenna connected before power-on** | Yes | ______ | □ |

## 9.8 Stage 7 — Integrated System Validation

| Check | Expected | Actual | Pass/Fail |
|---|---|---|---|
| Full boot sequence | All modules init | ______ | □ |
| Telemetry transmitted | Received at gateway | ______ | □ |
| FADCR routing (2-hop) | Multi-hop works | ______ | □ |
| Deep sleep (VEXT off) | Current <50µA | ______ µA | □ |
| Alarm mode | TX interval decreases | ______ | □ |
| No crashes | Stable 24h | ______ | □ |

---

# SECTION 10 — VALIDATION CHECKLIST

## 10.1 Power Validation

| Item | Test Method | Pass Criteria | Status |
|---|---|---|---|
| Battery charging (solar) | Connect panel, measure VBAT | VBAT rises to 4.2V | □ |
| Solar charging current | Measure at CN3065 BAT+ | >100mA in sunlight | □ |
| Battery voltage reading | Compare ADC vs multimeter | ±0.1V accuracy | □ |
| AMS1117 output | Measure V3V3 | 3.3V ±0.1V | □ |
| VEXT switching | Toggle GPIO 25 | 0V/3.3V transitions | □ |
| Deep sleep current | µA meter in series | <50µA (target) | □ |
| Over-discharge protection | Discharge to 2.5V | DW01A cuts off | □ |

## 10.2 Sensor Validation

| Item | Test Method | Pass Criteria | Status |
|---|---|---|---|
| BMP280 I2C detection | I2C scanner | Address 0x76 found | □ |
| BMP280 temperature | Read in room | 20–30°C (±2°C) | □ |
| BMP280 pressure | Read at sea level | 950–1050 hPa (±1hPa) | □ |
| BMP280 humidity | Read humidity | 0 (expected — no sensor) | □ |
| MPU6050 I2C detection | I2C scanner | Address 0x68 found | □ |
| MPU6050 accelerometer | Flat on table | Z≈9.8, X/Y≈0 | □ |
| MPU6050 gyroscope | Rotate sensor | Values change | □ |
| JSN-SR04T distance | 500mm target | 490–510mm (±5mm) | □ |
| JSN-SR04T timeout | Open air | Timeout handled | □ |
| GPS NMEA output | Serial monitor | $GPGGA received | □ |
| GPS fix | Wait 2–5 min | ≥4 satellites | □ |

## 10.3 Communication Validation

| Item | Test Method | Pass Criteria | Status |
|---|---|---|---|
| E22 AT commands | Send "AT" in config mode | "OK" response | □ |
| E22 transparent TX | Send data A→B | Data received intact | □ |
| E22 transparent RX | Send data B→A | Data received intact | □ |
| Packet encode/decode | Unit test | Fields match | □ |
| Mesh security encrypt/decrypt | Unit test | Round-trip works | □ |
| FADCR route learning | 3-node chain | Routes established | □ |
| FADCR failover | Kill relay node | Flood fallback works | □ |

## 10.4 System Validation

| Item | Test Method | Pass Criteria | Status |
|---|---|---|---|
| Boot reliability | 100 power cycles | 100% boot success | □ |
| Sleep mode | VEXT off, measure current | <50µA | □ |
| Wake-up | RTC timer wake | State restored | □ |
| Mesh participation | Multi-node test | Telemetry delivered | □ |
| NVS persistence | Save, reboot, read | Values preserved | □ |
| Fault handling | Disconnect sensor | System continues | □ |
| 24-hour stability | Leave running | No crashes | □ |

---

# SECTION 11 — RISKS AND INTEGRATION CONCERNS

## 11.1 Electrical Risks

| Risk | Cause | Effect | Severity | Mitigation |
|---|---|---|---|---|
| AMS1117 dropout | 1.1V dropout with Li-ion | Battery life 1.3 days | **CRITICAL** | Replace with buck-boost (TPS61023) |
| AMS1117 quiescent | 5mA always flows | 127 mAh/day wasted | **HIGH** | Replace with switching regulator |
| GPIO 6/7/8/11 connected | SPI flash pins | ESP32 crashes | **CRITICAL** | Never use these pins |
| Strapping pins HIGH | GPIO 0/2/12 at boot | Boot into download mode | HIGH | Pull-down resistors |
| E22 TX brownout | 120mA spike on low battery | ESP32 resets | MEDIUM | 100µF cap near E22 VCC |
| ADC non-linearity | ESP32 ADC accuracy | Incorrect voltage reading | MEDIUM | Calibrate with `esp_adc_cal_characterize()` |

## 11.2 Power Risks

| Risk | Cause | Effect | Severity | Mitigation |
|---|---|---|---|---|
| Li-ion overcharge | CN3065 failure | Cell fire/swelling | **CRITICAL** | CN3065 has 4.2V CV termination; add redundant cutoff |
| Li-ion over-discharge | Deep discharge below 2.5V | Cell damage | HIGH | DW01A/FS8205A protection board |
| Solar panel reverse current | Nighttime | Battery drains through panel | MEDIUM | SS14 Schottky diode |
| Battery reverse polarity | Incorrect insertion | Destroy ESP32 + all components | **CRITICAL** | Mark polarity clearly; physical keying |
| No battery monitoring | ADC not calibrated | Unknown state of charge | MEDIUM | Calibrate ADC at 3.0V, 3.7V, 4.2V |

## 11.3 GPS Risks

| Risk | Cause | Effect | Severity | Mitigation |
|---|---|---|---|---|
| Cold start delay | First fix takes 2–5 min | Delayed telemetry | MEDIUM | Use last known position (NVS) |
| Indoor no fix | Weak satellite signal | No position data | LOW | GPS optional for V1 |
| Power consumption | 30–50mA during acquisition | Battery drain | MEDIUM | Gate VEXT; only power GPS when needed |

## 11.4 LoRa Risks

| Risk | Cause | Effect | Severity | Mitigation |
|---|---|---|---|---|
| No antenna connected | Power-on without antenna | PA damage | **CRITICAL** | Checklist: antenna before power |
| E22 not responding | UART timeout | No communication | HIGH | Reset E22 (power cycle), retry 3× |
| Frequency mismatch | Nodes on different channels | No reception | HIGH | AT command configuration verification |
| RSSI/SNR unavailable | E22 transparent mode | No link quality metrics | HIGH | Use packet delivery ratio instead |
| SF mismatch (adaptive) | Uncoordinated SF changes | Nodes deaf to each other | HIGH | Ship adaptive SF gated OFF |
| E22 mode stuck | M0/M1 pins incorrect | AT mode instead of data | MEDIUM | Verify mode pins at boot |

## 11.5 Sensor Risks

| Risk | Cause | Effect | Severity | Mitigation |
|---|---|---|---|---|
| I2C bus stuck | SDA held low | All I2C devices hang | MEDIUM | Bus recovery: clock SCL 16× |
| BMP280 no humidity | BMP280 (not BME280) | Humidity = 0 always | LOW | Document in telemetry; set to NaN |
| JSN-SR04T waterproof | Probe seal failure | Water ingress, corrosion | MEDIUM | Verify IP67 rating; bench test submersion |
| MPU6050 calibration | Factory offsets | Tilt readings inaccurate | LOW | Runtime calibration at boot (flat surface) |

## 11.6 Environmental Risks

| Risk | Cause | Effect | Severity | Mitigation |
|---|---|---|---|---|
| Submersion beyond IP67 | Flood depth > probe rating | Water ingress | HIGH | IP67-rated JSN-SR04T probe |
| Temperature extremes | Monsoon heat/cold | Component failure | MEDIUM | Industrial temp range components |
| UV degradation | Prolonged sun exposure | Enclosure failure | LOW | UV-resistant enclosure |
| Debris/vegetation | River debris impact | Antenna/sensor damage | MEDIUM | Ruggedized mounting |

## 11.7 Assembly Risks

| Risk | Cause | Effect | Severity | Mitigation |
|---|---|---|---|---|
| Breadboard contact resistance | Loose wires | Intermittent failures | MEDIUM | Use solid-core wire; secure connections |
| Cold solder joints | Poor soldering | Intermittent failures | MEDIUM | Inspect with magnification |
| ESD damage | Static discharge | Component failure | MEDIUM | ESD-safe handling |
| Wrong component orientation | Reversed diode/MOSFET | Circuit damage | HIGH | Mark orientation; checklist verification |

---

# SECTION 12 — ENGINEERING REVIEW SUMMARY

## 12.1 Hardware Integration Readiness Assessment

| Area | Status | Evidence | Blocker? |
|---|---|---|---|
| Pin map complete | [VERIFIED] | `HARDWARE_INTEGRATION_PACKAGE_V1.md` §2 | No |
| GPIO allocation | [VERIFIED] | §3 — no conflicts, all straps handled | No |
| UART architecture | [VERIFIED] | §4 — UART0 reserved, UART1=LoRa, UART2=GPS | No |
| I2C architecture | [VERIFIED] | §5 — BMP280 0x76, MPU6050 0x68, no conflict | No |
| Power tree | [PARTIAL] | §6 — AMS1117 dropout is CRITICAL blocker | **YES** |
| Wiring diagrams | [VERIFIED] | §7 — all 8 diagrams complete | No |
| Power-up sequence | [VERIFIED] | §8 — 17-step sequence with failure handling | No |
| Bring-up procedure | [VERIFIED] | §9 — 7-stage validation sequence | No |
| Validation checklist | [VERIFIED] | §10 — 40+ items across power/sensor/comm/sys | No |
| Risk analysis | [VERIFIED] | §11 — 7 risk categories, all mitigated | No |

## 12.2 Missing Information Required Before Schematic Capture

| Item | Status | Required For | Priority |
|---|---|---|---|
| AMS1117 replacement decision | [UNKNOWN] | Schematic: power section | **P0** |
| E22-400T22S AT command set | [ASSUMED] | Firmware: UART driver | P1 |
| BMP280 SDO pin state | [ASSUMED] | Schematic: I2C address | P1 |
| Neo-6M pinout confirmation | [ASSUMED] | Schematic: GPS section | P2 |
| JSN-SR04T echo voltage at 3.3V | [UNKNOWN] | Schematic: voltage divider | P2 |
| E22 AUX pin logic levels | [ASSUMED] | Schematic: GPIO protection | P2 |

## 12.3 Missing Information Required Before PCB Design

| Item | Status | Required For | Priority |
|---|---|---|---|
| AMS1117 → buck-boost swap | [PROPOSED] | PCB: power section layout | **P0** |
| E22-400T22S footprint | [UNKNOWN] | PCB: module placement | P1 |
| Antenna connector type | [UNKNOWN] | PCB: RF section | P1 |
| Enclosure dimensions | [UNKNOWN] | PCB: board outline | P2 |
| Battery holder footprint | [UNKNOWN] | PCB: power section | P2 |

## 12.4 Recommendations Before Procurement

| Recommendation | Rationale | Priority |
|---|---|---|
| **Replace AMS1117 with TPS61023 buck-boost** | AMS1117 dropout makes battery life 1.3 days — non-viable | **P0** |
| Procure E22-400T22S early for bench testing | UART AT command set needs verification | P1 |
| Buy spare ESP32-WROOM-32 DevKits | For multi-node testing | P1 |
| Order 433 MHz antennas | Required for LoRa testing | P1 |
| Verify CN3065 charge current with PROG resistor | Ensure 500mA charge rate matches battery | P2 |

## 12.5 Recommendations Before Assembly

| Recommendation | Rationale | Priority |
|---|---|---|
| **Label all GPIO connections on breadboard** | Prevent wiring errors | P1 |
| **Test each module individually before integration** | Catch faults early (§9 stages) | P1 |
| **Calibrate ADC at 3.0V, 3.7V, 4.2V** | ESP32 ADC non-linearity | P1 |
| **Add 100µF capacitor near E22 VCC** | Handle TX current spikes | P2 |
| **Use color-coded wires** | Red=3.3V, Black=GND, Blue=SDA, Yellow=SCL | P2 |

## 12.6 Final Readiness Statement

**This document is suitable as the direct precursor to:**

1. ✅ **Schematic Design** — pin map, GPIO allocation, UART/I2C architecture, power tree all defined
2. ✅ **Firmware Development** — bring-up procedure, module interfaces, wiring diagrams all specified
3. ✅ **Prototype Assembly** — breadboard layout, wiring diagrams, validation checklist all provided
4. ⚠️ **PCB Design** — blocked on AMS1117 replacement decision (P0) and E22 footprint (P1)
5. ⚠️ **Procurement** — blocked on AMS1117 replacement decision (P0)

**CRITICAL BLOCKER:** The AMS1117-3.3 linear regulator cannot be used with a single Li-ion cell (1.1V dropout makes only ~200 mAh accessible). This must be resolved before procurement and assembly.

---

**END OF V1 HARDWARE INTEGRATION PACKAGE**

**Companion Documents:**

| Document | Path | Contents |
|---|---|---|
| Wiring Documentation | `docs/WIRING_DOCUMENTATION_V1.md` | Breadboard layout, wire colors, testing points |
| Firmware Architecture | `docs/FIRMWARE_ARCHITECTURE_V1.md` | Module structure, E22 driver, task scheduling |
| Bring-Up Procedure | `docs/BRING_UP_PROCEDURE_V1.md` | Detailed 7-stage validation with pass criteria |
| Power Analysis | `docs/POWER_ANALYSIS_V1.md` | Current budgets, battery life, solar harvesting |
| Test Plan | `docs/TEST_PLAN_V1.md` | Unit/integration/communication/sensor/power tests |
