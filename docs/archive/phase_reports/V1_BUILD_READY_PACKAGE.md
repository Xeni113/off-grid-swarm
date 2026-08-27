# V1 Build-Ready Package

**Date:** 2026-08-19
**Status:** FINAL — Build-Ready
**Purpose:** Single source of truth for prototype construction

---

## 1. Final Hardware Inventory

| # | Component | Part | Qty | Cost |
|---|---|---|---|---|
| 1 | MCU | ESP32-WROOM-32 DevKit | 1 | $3.00 |
| 2 | Radio | EBYTE E22-400T22S (433 MHz) | 1 | $2.50 |
| 3 | Barometer | BMP280 (I2C 0x76) | 1 | $1.00 |
| 4 | IMU | MPU-6050 (GY-521, I2C 0x68) | 1 | $1.50 |
| 5 | Water Level | JSN-SR04T-2.0 (waterproof) | 1 | $2.00 |
| 6 | GPS | u-blox Neo-6M | 1 | $3.00 |
| 7 | Battery | Samsung INR18650-30Q (3000mAh) | 1 | $3.00 |
| 8 | Protection | DW01A + FS8205A | 1 | $0.50 |
| 9 | Charger | CN3065 module | 1 | $1.00 |
| 10 | Regulator | AMS1117-3.3 | 1 | $0.20 |
| 11 | Solar Panel | 5W 6V | 1 | $5.00 |
| 12 | Antenna | 433 MHz 6dBi SMA | 1 | $2.00 |
| 13 | Diode | SS14 Schottky | 1 | $0.10 |
| 14 | Polyfuse | MF-MSMF100 (1A) | 1 | $0.30 |
| 15-27 | Passives + Connectors + LEDs | See §11 | — | $1.40 |
| 28-34 | Dev Supplies | Breadboard, wires, solder | — | $8.50 |
| **TOTAL** | | | | **$35.00** |

---

## 2. Final Pin Map (GPIO 9/10 Removed)

| GPIO | Function | Direction | Safety |
|---|---|---|---|
| 0 | Boot Select | Strapping | SAFE (pull-up 10kΩ to 3.3V) |
| 1 | UART0 TX | Output | SAFE (USB Serial) |
| 2 | Status LED | Output | SAFE (330Ω → LED) |
| 3 | UART0 RX | Input | SAFE (USB Serial) |
| 4 | E22 AUX | Input | SAFE (10kΩ pull-up) |
| 5 | JSN TRIG | Output | SAFE |
| 6-8 | SPI Flash | — | DO NOT USE |
| 9 | SPI Flash | — | DO NOT USE |
| 10 | SPI Flash | — | DO NOT USE |
| 11 | SPI Flash | — | DO NOT USE |
| 12 | Boot Select | Strapping | SAFE (pull-down) |
| **13** | **E22 TXD** | **Output** | **SAFE** |
| **14** | **E22 RXD** | **Input** | **SAFE** |
| 15 | Free | — | SAFE |
| 16 | GPS TX | Input | SAFE |
| 17 | GPS RX | Output | SAFE |
| 18 | JSN ECHO | Input | SAFE (1kΩ series) |
| 19 | Free | — | SAFE |
| 21 | I2C SDA | Bidir | SAFE (4.7kΩ pull-up) |
| 22 | I2C SCL | Output | SAFE (4.7kΩ pull-up) |
| 23 | Free | — | SAFE |
| 25 | VEXT CTRL | Output | SAFE |
| 26 | E22 M1 | Output | SAFE (10kΩ pull-down) |
| 27 | E22 M0 | Output | SAFE (10kΩ pull-down) |
| 32-33 | Free | — | SAFE |
| 34 | GPS TX | Input | SAFE (input-only) |
| 35 | Free | — | SAFE (input-only) |
| 36 | Battery ADC | ADC | SAFE |
| 39 | Solar ADC | ADC | SAFE |

---

## 3. Final UART Map

| UART | TX | RX | Purpose | Baud |
|---|---|---|---|---|
| UART0 | GPIO 1 | GPIO 3 | USB Serial | 115200 |
| UART1 | GPIO 13 | GPIO 14 | E22 LoRa | 9600 |
| UART2 | GPIO 17 | GPIO 16 | GPS Neo-6M | 9600 |

---

## 4. Final I2C Map

| Device | Address | SDA | SCL | Power |
|---|---|---|---|---|
| BMP280 | 0x76 | GPIO 21 | GPIO 22 | V3V3 (always-on) |
| MPU6050 | 0x68 | GPIO 21 | GPIO 22 | VEXT (switched) |

Pull-ups: 4.7kΩ to 3.3V on SDA and SCL.

---

## 5. Final Power Tree

```
Solar (5W 6V) → SS14 → CN3065 → Battery (3.7V 3000mAh) → AMS1117 → V3V3 (3.3V)
                                        │
                                        └→ N-MOSFET (GPIO25) → VEXT (3.3V switched)
```

| Rail | Voltage | Consumers |
|---|---|---|
| VBAT | 3.0–4.2V | AMS1117, CN3065, ADC dividers |
| V3V3 | 3.3V | ESP32, E22, BMP280, I2C pull-ups |
| VEXT | 3.3V | MPU6050, JSN-SR04T, GPS |

---

## 6. Final Wiring Table

| Signal | ESP32 | Peripheral | Wire |
|---|---|---|---|
| E22 TXD | GPIO 13 | E22 RXD | Green |
| E22 RXD | GPIO 14 | E22 TXD | Orange |
| E22 AUX | GPIO 4 | E22 AUX | White |
| E22 M0 | GPIO 27 | E22 M0 | White |
| E22 M1 | GPIO 26 | E22 M1 | White |
| E22 VCC | 3V3 | E22 VCC | Red |
| E22 GND | GND | E22 GND | Black |
| GPS TX | GPIO 16 | Neo-6M TX | Yellow |
| GPS RX | GPIO 17 | Neo-6M RX | Yellow |
| GPS VCC | VEXT | Neo-6M VCC | Purple |
| GPS GND | GND | Neo-6M GND | Black |
| I2C SDA | GPIO 21 | BMP280/MPU6050 SDA | Blue |
| I2C SCL | GPIO 22 | BMP280/MPU6050 SCL | Yellow |
| BMP VCC | V3V3 | BMP280 VCC | Red |
| BMP GND | GND | BMP280 GND | Black |
| MPU VCC | VEXT | MPU6050 VCC | Purple |
| MPU GND | GND | MPU6050 GND | Black |
| JSN TRIG | GPIO 5 | JSN-SR04T TRIG | White |
| JSN ECHO | GPIO 18 | JSN-SR04T ECHO | White (1kΩ series) |
| JSN VCC | VEXT | JSN-SR04T VCC | Purple |
| JSN GND | GND | JSN-SR04T GND | Black |
| VEXT CTRL | GPIO 25 | N-MOSFET Gate | White |
| LED | GPIO 2 | 330Ω → LED | Green |
| BAT ADC | GPIO 36 | 100k/100k divider | Brown |
| SOL ADC | GPIO 39 | 200k/100k divider | Gray |

---

## 7. Final Net List

| Net | Connections |
|---|---|
| VBAT | Battery(+), AMS1117 VIN, CN3065 BAT+, 100k divider |
| V3V3 | AMS1117 VOUT, ESP32 3V3, E22 VCC, BMP280 VCC, I2C pull-ups |
| VEXT | N-MOSFET drain, MPU6050 VCC, JSN VCC, GPS VCC |
| GND | Battery(−), all GND connections |
| I2C_SDA | GPIO 21, BMP280 SDA, MPU6050 SDA, 4.7kΩ pull-up |
| I2C_SCL | GPIO 22, BMP280 SCL, MPU6050 SCL, 4.7kΩ pull-up |

---

## 8. Final Passive Components

| Ref | Value | Purpose |
|---|---|---|
| R1 | 4.7kΩ | I2C SDA pull-up |
| R2 | 4.7kΩ | I2C SCL pull-up |
| R3 | 100kΩ | Battery ADC divider (top) |
| R4 | 100kΩ | Battery ADC divider (bottom) |
| R5 | 200kΩ | Solar ADC divider (top) |
| R6 | 100kΩ | Solar ADC divider (bottom) |
| R7 | 330Ω | Status LED |
| R8 | 10kΩ | GPIO 0 pull-up (normal boot from flash) |
| R9 | 10kΩ | GPIO 12 pull-down |
| R10 | 10kΩ | E22 M0 pull-down |
| R11 | 10kΩ | E22 M1 pull-down |
| R12 | 10kΩ | E22 AUX pull-up |
| R13 | 1kΩ | JSN echo protection |
| C1 | 100nF | E22 decoupling |
| C2 | 100nF | BMP280 decoupling |
| C3 | 10µF | AMS1117 input |
| C4 | 22µF | AMS1117 output |

---

## 9. Final Connector List

| Connector | Type | Pins | Purpose |
|---|---|---|---|
| J1 | JST-PH-2 | 2 | Battery |
| J2 | JST-PH-2 | 2 | Solar |
| J3 | Header 2×3 | 6 | E22 LoRa |
| J4 | Header 1×4 | 4 | BMP280 |
| J5 | Header 1×4 | 4 | MPU6050 |
| J6 | Header 1×4 | 4 | JSN-SR04T |
| J7 | Header 1×4 | 4 | GPS Neo-6M |
| J8 | Header 1×3 | 3 | Debug UART |
| J9 | Micro-USB | — | Programming |

---

## 10. Final Test Points

| TP | Net | Purpose |
|---|---|---|
| TP1 | VBAT | Battery voltage |
| TP2 | V3V3 | 3.3V rail |
| TP3 | VEXT | Sensor power |
| TP4 | GND | Reference |
| TP5 | I2C_SDA | Bus debug |
| TP6 | I2C_SCL | Bus debug |
| TP7 | E22_TXD | LoRa UART |
| TP8 | E22_AUX | Radio status |

---

## 11. Final Bring-Up Order

1. ESP32 boot (USB Serial)
2. I2C scan (BMP280 0x76, MPU6050 0x68)
3. BMP280 read (temp + pressure)
4. MPU6050 read (accel + gyro)
5. JSN-SR04T read (distance)
6. E22 LoRa test (AT commands + TX/RX)
7. GPS test (NMEA sentences)
8. Full system test (telemetry cycle)

---

## 12. Final Firmware-Hardware Interface

```cpp
// Pin definitions
#define E22_TXD_PIN 13    // UART1 TX → E22 RXD
#define E22_RXD_PIN 14    // UART1 RX ← E22 TXD
#define E22_AUX_PIN 4     // Module status
#define E22_M0_PIN 27     // Mode bit 0
#define E22_M1_PIN 26     // Mode bit 1
#define GPS_RX_PIN 16     // UART2 RX (NMEA input from Neo-6M TX)
#define GPS_TX_PIN 17     // UART2 TX (config output to Neo-6M RX)
#define I2C_SDA_PIN 21    // I2C data
#define I2C_SCL_PIN 22    // I2C clock
#define JSN_TRIG_PIN 5    // Trigger output
#define JSN_ECHO_PIN 18   // Echo input
#define VEXT_CTRL_PIN 25  // Sensor power
#define BAT_ADC_PIN 36    // Battery voltage
#define SOL_ADC_PIN 39    // Solar voltage
#define LED_STATUS_PIN 2  // Status LED

// UART1 remap (GPIO 13/14 instead of default 9/10)
#define SerialLoRa Serial1
```

---

**END OF BUILD-READY PACKAGE**
