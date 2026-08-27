# V1 Final GPIO Map

**Date:** 2026-08-19
**MCU:** ESP32-WROOM-32 DevKit
**Status:** FINAL — Build-Ready

---

## GPIO Allocation

| GPIO | Function | Direction | Safety | Boot State | Notes |
|---|---|---|---|---|---|
| 0 | Boot Select | Strapping | **SAFE** | Must be HIGH | Pull-up 10kΩ to 3.3V |
| 1 | UART0 TX | Output | **SAFE** | — | USB Serial (reserved) |
| 2 | Status LED | Output | **SAFE** | Must be LOW | 330Ω → LED → GND |
| 3 | UART0 RX | Input | **SAFE** | — | USB Serial (reserved) |
| 4 | E22 AUX | Input | **SAFE** | — | Add 10kΩ pull-up to 3.3V |
| 5 | JSN TRIG | Output | **SAFE** | Must be HIGH | Internal pull-up sufficient |
| 6 | SPI Flash | — | **DO NOT USE** | — | Flash clock |
| 7 | SPI Flash | — | **DO NOT USE** | — | Flash data |
| 8 | SPI Flash | — | **DO NOT USE** | — | Flash data |
| 9 | SPI Flash | — | **DO NOT USE** | — | SD_DATA_2 (WP) |
| 10 | SPI Flash | — | **DO NOT USE** | — | SD_DATA_3 (HOLD) |
| 11 | SPI Flash | — | **DO NOT USE** | — | Flash CS |
| 12 | Boot Select | Strapping | **SAFE** | Must be LOW | VDD_SDIO voltage |
| 13 | E22 TXD | Output | **SAFE** | — | ESP32 TX → E22 RXD |
| 14 | E22 RXD | Input | **SAFE** | — | E22 TXD → ESP32 RX |
| 15 | Free | — | **SAFE** | — | Boot message control |
| 16 | GPS TX | Input | **SAFE** | — | GPS NMEA → ESP32 (input-only OK) |
| 17 | GPS RX | Output | **SAFE** | — | ESP32 → GPS config (optional) |
| 18 | JSN ECHO | Input | **SAFE** | — | Echo pulse from sensor |
| 19 | Free | — | **SAFE** | — | VSPI MISO (available) |
| 21 | I2C SDA | Bidir | **SAFE** | — | BMP280 + MPU6050 |
| 22 | I2C SCL | Output | **SAFE** | — | BMP280 + MPU6050 |
| 23 | Free | — | **SAFE** | — | VSPI MOSI (available) |
| 25 | VEXT CTRL | Output | **SAFE** | — | N-MOSFET gate (sensors ON) |
| 26 | E22 M1 | Output | **SAFE** | — | LoRa mode bit 1 |
| 27 | E22 M0 | Output | **SAFE** | — | LoRa mode bit 0 |
| 32 | Free | — | **SAFE** | — | ADC1 + Touch (available) |
| 33 | Free | — | **SAFE** | — | ADC1 + Touch (available) |
| 34 | Free | Input | **SAFE** | — | Input-only (available for expansion) |
| 35 | Free | — | **SAFE** | — | Input-only (unused) |
| 36 | Battery ADC | ADC In | **SAFE** | — | 100k/100k divider |
| 39 | Solar ADC | ADC In | **SAFE** | — | 200k/100k divider |

---

## Pin Reassignment Summary

**REMOVED:** GPIO 9, GPIO 10 (SPI Flash — SD_DATA_2, SD_DATA_3)

**ADDED:** GPIO 13 (E22 TXD), GPIO 14 (E22 RXD)

| Signal | Old Pin | New Pin | Reason |
|---|---|---|---|
| E22 TXD (ESP32→Radio) | GPIO 9 | **GPIO 13** | GPIO 9 is SPI flash |
| E22 RXD (Radio→ESP32) | GPIO 10 | **GPIO 14** | GPIO 10 is SPI flash |

---

## UART Mapping (Final)

| UART | TX Pin | RX Pin | Purpose | Baud |
|---|---|---|---|---|
| UART0 | GPIO 1 | GPIO 3 | USB Serial (debug) | 115200 |
| UART1 | GPIO 13 | GPIO 14 | E22-400T22S LoRa | 9600 |
| UART2 | GPIO 17 | GPIO 16 | Neo-6M GPS | 9600 |

**Note:** UART1 is remapped from default GPIO 9/10 to GPIO 13/14 using `Serial1.begin(9600, SERIAL_8N1, 14, 13)` in firmware.

---

## Safety Verification

| Check | Status |
|---|---|
| No GPIO 6/7/8/9/10/11 connections | ✅ PASS |
| No boot strap conflicts (0 HIGH, 2 LOW, 12 LOW) | ✅ PASS |
| No input-only pin misuse (34, 35, 36, 39) | ✅ PASS |
| No ADC2/WiFi conflicts (WiFi not used) | ✅ PASS |
| All assigned pins are safe after boot | ✅ PASS |

---

**END OF FINAL GPIO MAP**
