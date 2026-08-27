# Hardware Integration Package — Off-Grid Swarm V1 (Frozen Hardware)

**Date:** 2026-08-19
**Hardware Freeze Version:** V1.0
**Target:** ESP32-WROOM-32 + EBYTE E22-400T22S (433 MHz)

> **CRITICAL:** This document supersedes all prior hardware docs that assumed ESP32-S3 + SX1262. The frozen hardware is fundamentally different — different MCU, different radio interface (UART vs SPI), different chemistry (Li-ion vs LiFePO4), different charger.

---

## 1. Pin Map (Authoritative)

### 1.1 LoRa Radio — EBYTE E22-400T22S (UART Interface)

The E22-400T22S is a **UART-based** LoRa module (not SPI like SX1262). This is the single largest firmware integration change.

| E22-400T22S Pin | ESP32-WROOM-32 GPIO | Direction | Function |
|---|---|---|---|
| VCC | 5V (Vin) or 3.3V | Power | Module power (3.3–5.5V range) |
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

**Default Configuration (set via AT commands during provisioning):**
- Baud rate: 9600 (module default)
- Air data rate: ~3 kbps (SF12/BW125 equivalent)
- UART: 8N1, 9600 baud
- Channel: 433.0 MHz
- TX power: +22 dBm (22 = 158 mW)
- Node ID: 0x0001–0x00FF (mesh addressing)
- I/O mode: UART (not fixed)

### 1.2 GPS — u-blox Neo-6M

| Neo-6M Pin | ESP32-WROOM-32 GPIO | Direction | Function |
|---|---|---|---|
| VCC | 3.3V (VEXT) | Power | Switched power (off in sleep) |
| GND | GND | Ground | Common ground |
| TX | GPIO 16 (UART2 RX) | GPS→MCU | NMEA sentences @ 9600 baud |
| RX | GPIO 17 (UART2 TX) | MCU→GPS | Config commands (optional) |

**Note:** GPS TX (NMEA) goes to GPIO 16 (UART2 RX). GPS RX (config commands) uses GPIO 17 (UART2 TX). GPIO 34 is input-only and cannot be used as UART TX.

**Alternative GPS Wiring (if GPIO 34/35 unavailable):**
| Neo-6M Pin | ESP32-WROOM-32 GPIO | Direction |
|---|---|---|
| TX | GPIO 25 (ADC2_CH8) | GPS→MCU |
| RX | GPIO 26 (shared with LoRa M1) | MCU→GPS |

**Recommendation:** Use GPIO 16/17 for GPS (UART2 default pins). GPIO 34 is input-only and cannot be used as UART TX. If GPS is not fitted (V1 optional), leave GPIO 16/17 unconnected.

### 1.3 I2C Bus — BMP280 + MPU6050

| I2C Device | Address | ESP32-WROOM-32 GPIO | Notes |
|---|---|---|---|
| BMP280 | 0x76 | SDA = GPIO 21, SCL = GPIO 22 | Default I2C bus |
| MPU6050 | 0x68 | SDA = GPIO 21, SCL = GPIO 22 | Shared bus, no conflict |

**I2C Pull-ups:** 4.7kΩ to 3.3V on both SDA and SCL (internal pull-ups on ESP32 are too weak for reliable I2C).

### 1.4 Ultrasonic Sensor — JSN-SR04T

| JSN-SR04T Pin | ESP32-WROOM-32 GPIO | Direction | Function |
|---|---|---|---|
| VCC | VEXT (3.3V switched) | Power | Off in sleep |
| GND | GND | Ground | Common ground |
| TRIG | GPIO 5 | MCU→Sensor | Trigger pulse (10µs HIGH) |
| ECHO | GPIO 18 | Sensor→MCU | Echo pulse (timeout ~30ms) |

**Note:** JSN-SR04T-2.0 operates at 3.3V–5.5V. On VEXT (3.3V), echo voltage ≤ 3.3V — safe for ESP32 GPIO without level shifting.

### 1.5 Power Management

| Signal | ESP32-WROOM-32 GPIO | Divider | Function |
|---|---|---|---|
| Battery ADC | GPIO 36 (VP, ADC1_CH0) | 100kΩ/100kΩ (1:1) | Li-ion voltage (4.2V FSR) |
| Solar ADC | GPIO 39 (VN, ADC1_CH3) | 200kΩ/100kΩ (2:1) | Solar voltage (9.9V FSR) |
| VEXT Control | GPIO 25 | Direct (via N-MOSFET) | HIGH = sensors ON, LOW = OFF |
| Status LED | GPIO 2 | Direct (via 330Ω) | Boot/status indicator |

### 1.6 UART Assignments

| UART | TX GPIO | RX GPIO | Function | Baud |
|---|---|---|---|---|
| UART0 | 1 (reserved) | 3 (reserved) | USB Serial (programming/debug) | 115200 |
| UART1 | 9 | 10 | **E22-400T22S LoRa** | 9600 |
| UART2 | 17 | 16 | **u-blox Neo-6M GPS** | 9600 |

**⚠ CRITICAL:** UART0 (GPIO 1/3) is reserved for USB-Serial. Do not reassign.

### 1.7 GPIO Allocation Summary

| GPIO | Function | Type | Notes |
|---|---|---|---|
| 0 | Strapping | — | Must be LOW at boot (normal mode) |
| 1 | UART0 TX | Output | Reserved for USB serial |
| 2 | Status LED | Output | 330Ω series resistor |
| 3 | UART0 RX | Input | Reserved for USB serial |
| 4 | E22 AUX | Input | Module status/interrupt |
| 5 | JSN-SR04T TRIG | Output | 10µs pulse |
| 6 | — | — | SPI Flash (DO NOT USE) |
| 7 | — | — | SPI Flash (DO NOT USE) |
| 8 | — | — | SPI Flash (DO NOT USE) |
| 9 | UART1 TX | Output | → E22 RXD |
| 10 | UART1 RX | Input | ← E22 TXD |
| 11 | — | — | SPI Flash (DO NOT USE) |
| 12 | Strapping | — | Must be LOW at boot |
| 13 | — | — | ADC2 (avoid if WiFi needed) |
| 14 | — | — | ADC2 (avoid if WiFi needed) |
| 15 | — | — | ADC2 (avoid if WiFi needed) |
| 16 | UART2 RX | Input | ← GPS TX |
| 17 | UART2 TX | Output | → GPS RX |
| 18 | JSN-SR04T ECHO | Input | Echo pulse width |
| 19 | — | — | Free (VSPI MISO) |
| 21 | I2C SDA | Bidir | BMP280 + MPU6050 |
| 22 | I2C SCL | Output | BMP280 + MPU6050 |
| 23 | — | — | Free (VSPI MOSI) |
| 25 | VEXT Control | Output | HIGH = sensor power ON |
| 26 | E22 M1 | Output | LoRa mode select |
| 27 | E22 M0 | Output | LoRa mode select |
| 32 | — | — | Free (ADC1, Touch) |
| 33 | — | — | Free (ADC1, Touch) |
| 34 | GPS TX (input-only) | Input | NMEA from Neo-6M |
| 35 | GPS RX (input-only) | Output | Config to Neo-6M (optional) |
| 36 | Battery ADC | ADC Input | Li-ion voltage divider |
| 39 | Solar ADC | ADC Input | Solar voltage divider |

**Reserved GPIOs (DO NOT USE):** 6, 7, 8, 11 (SPI Flash)

**Strapping GPIOs (must be LOW at boot):** 0, 2, 12

---

## 2. Power Distribution Map

```
┌─────────────────────────────────────────────────────────────────┐
│                     POWER ARCHITECTURE                          │
├─────────────────────────────────────────────────────────────────┤
│                                                                 │
│  ┌──────────────┐    ┌──────────────┐    ┌──────────────────┐  │
│  │ 5W 6V Solar  │───▶│ SS14 Schottky│───▶│ CN3065 Li-ion    │  │
│  │ Panel        │    │ Diode        │    │ Charger          │  │
│  └──────────────┘    └──────────────┘    └────────┬─────────┘  │
│                                                   │            │
│                                    ┌──────────────▼─────────┐  │
│                                    │ Samsung INR18650-30Q    │  │
│                                    │ 3000mAh Li-ion (3.7V)   │  │
│                                    │ + DW01A/FS8205A Prot.   │  │
│                                    └──────────────┬─────────┘  │
│                                                   │            │
│                              ┌─────────────────────┤            │
│                              │                     │            │
│                    ┌─────────▼─────────┐   ┌──────▼──────────┐ │
│                    │ 3.3V LDO          │   │ VEXT Switch     │ │
│                    │ (AMS1117-3.3)     │   │ (GPIO 25 →      │ │
│                    │ Always-on rail    │   │  N-MOSFET →     │ │
│                    └─────────┬─────────┘   │  sensors)       │ │
│                              │             └──────┬──────────┘ │
│           ┌──────────────────┼─────────────────────┤            │
│           │                  │                     │            │
│  ┌────────▼────────┐ ┌──────▼──────┐  ┌──────────▼──────────┐ │
│  │ ESP32-WROOM-32  │ │ E22-400T22S │  │ BMP280 + MPU6050    │ │
│  │ (always-on)     │ │ LoRa Radio  │  │ JSN-SR04T           │ │
│  │                 │ │ (always-on) │  │ GPS (Neo-6M)        │ │
│  └─────────────────┘ └─────────────┘  └─────────────────────┘ │
│                                                                 │
└─────────────────────────────────────────────────────────────────┘
```

### 2.1 Rail Definitions

| Rail | Voltage | Source | Consumers | Switched? |
|---|---|---|---|---|
| VBAT | 3.0–4.2V | Li-ion cell | CN3065 input, LDO input | No (always connected) |
| V3V3 | 3.3V | AMS1117-3.3 LDO | ESP32, E22-400T22S | No (always-on) |
| VEXT | 3.3V | GPIO 25 → N-MOSFET | BMP280, MPU6050, JSN-SR04T, Neo-6M | **YES** (off in sleep) |
| VSOLAR | 0–6V | Solar panel | CN3065 input | No (panel always connected) |

### 2.2 Protection Components

| Component | Location | Purpose |
|---|---|---|
| SS14 Schottky Diode | Solar panel → CN3065 | Reverse current blocking |
| 1A Resettable Polyfuse | VBAT → LDO | Overcurrent protection |
| DW01A + FS8205A | On battery cell | Over-discharge (2.5V), overcurrent, short-circuit |
| 330Ω Resistor | GPIO 2 → LED | Status LED current limiting |
| 4.7kΩ × 2 | I2C bus | SDA/SCL pull-ups to 3.3V |

### 2.3 ADC Voltage Dividers

| Measurement | Divider | FSR | ADC Channel | Accuracy |
|---|---|---|---|---|
| Battery voltage | 100kΩ / 100kΩ (1:1) | 6.6V | GPIO 36 (ADC1_CH0) | ±0.1V @ 3.7V |
| Solar voltage | 200kΩ / 100kΩ (2:1) | 9.9V | GPIO 39 (ADC1_CH3) | ±0.15V @ 6V |

**Note:** ESP32 ADC non-linearity at extremes — calibrate in firmware using `esp_adc_cal_characterize()`.

---

## 3. Complete Node Pin Map (Quick Reference)

```
┌─────────────────────────────────────────────────────────────┐
│                    ESP32-WROOM-32 DevKit                     │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  [VIN]───────────────────────────────────[3V3]              │
│   │                                      │                  │
│   │  ┌─────────────────────────────┐     │                  │
│   │  │ GPIO0  (strapping, LED)    │     │                  │
│   │  │ GPIO1  (UART0 TX)          │     │                  │
│   │  │ GPIO2  (strapping, STATUS) │────▶│──330Ω──▶LED──GND│
│   │  │ GPIO3  (UART0 RX)          │     │                  │
│   │  │ GPIO4  (E22 AUX)           │◀────│── E22 AUX        │
│   │  │ GPIO5  (JSN TRIG)          │────▶│── JSN TRIG       │
│   │  │ GPIO6  (FLASH - DO NOT USE)│     │                  │
│   │  │ GPIO7  (FLASH - DO NOT USE)│     │                  │
│   │  │ GPIO8  (FLASH - DO NOT USE)│     │                  │
│   │  │ GPIO9  (UART1 TX → E22 RXD)│────▶│── E22 RXD       │
│   │  │ GPIO10 (UART1 RX ← E22 TXD)│◀────│── E22 TXD       │
│   │  │ GPIO11 (FLASH - DO NOT USE)│     │                  │
│   │  │ GPIO12 (strapping)          │     │                  │
│   │  │ GPIO13 (free)               │     │                  │
│   │  │ GPIO14 (free)               │     │                  │
│   │  │ GPIO15 (free)               │     │                  │
│   │  │ GPIO16 (UART2 RX ← GPS TX) │◀────│── GPS TX         │
│   │  │ GPIO17 (UART2 TX → GPS RX) │────▶│── GPS RX         │
│   │  │ GPIO18 (JSN ECHO)           │◀────│── JSN ECHO       │
│   │  │ GPIO19 (free)               │     │                  │
│   │  │ GPIO21 (I2C SDA)            │◀───▶│── BMP280 SDA     │
│   │  │ GPIO22 (I2C SCL)            │────▶│── MPU6050 SDA    │
│   │  │ GPIO23 (free)               │     │   BMP280 SCL     │
│   │  │ GPIO25 (VEXT Ctrl)          │────▶│── MPU6050 SCL    │
│   │  │ GPIO26 (E22 M1)             │────▶│── N-MOSFET Gate  │
│   │  │ GPIO27 (E22 M0)             │────▶│── E22 M1         │
│   │  │ GPIO32 (free)               │     │── E22 M0         │
│   │  │ GPIO33 (free)               │     │                  │
│   │  │ GPIO34 (GPS TX input-only)  │◀────│── GPS TX         │
│   │  │ GPIO35 (GPS RX input-only)  │     │                  │
│   │  │ GPIO36 (BAT ADC)            │◀────│── 100k/100k div  │
│   │  │ GPIO39 (SOLAR ADC)          │◀────│── 200k/100k div  │
│   │  └─────────────────────────────┘     │                  │
│   │                                      │                  │
│  [GND]──────────────────────────────────[GND]               │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

---

## 4. Firmware Implications (Critical Differences from Existing Code)

### 4.1 MCU Change: ESP32-S3 → ESP32-WROOM-32

| Feature | ESP32-S3 | ESP32-WROOM-32 | Impact |
|---|---|---|---|
| CPU | Dual-core 240 MHz | Dual-core 240 MHz | Same |
| Flash | 8 MB (on-module) | 4 MB (on-module) | OTA partition layout changes |
| RAM | 512 KB SRAM + PSRAM | 520 KB SRAM (no PSRAM) | Slightly less RAM, no PSRAM |
| Deep sleep | ~7 µA typ | ~10 µA typ | Slightly higher sleep current |
| ADC | 2× 12-bit SAR | 1× 12-bit SAR (ADC1 only) | Must use ADC1 pins only |
| GPIO | 0–48 (more pins) | 0–39 (fewer pins) | Pin assignments change |
| USB | Native USB-OTG | No native USB (needs CH340/CP2102) | DevKit has USB-Serial bridge |
| Radio | WiFi + BLE 5 | WiFi + BT Classic | WiFi/BLE stack different |
| Deep sleep wake | RTC GPIO 0–21 | RTC GPIO 0–39 | More wake sources |

**Key firmware changes required:**
1. Update `platformio.ini` board target from `esp32-s3-devkitc-1` to `esp32dev`
2. Update `hal_interface.h` pin definitions
3. Update ADC calibration (ADC1 only on WROOM-32)
4. Update deep sleep implementation (different RTC memory layout)
5. Remove PSRAM assumptions
6. Update WiFi/BLE initialization if used

### 4.2 Radio Change: SX1262 (SPI) → E22-400T22S (UART)

| Feature | SX1262 (SPI) | E22-400T22S (UART) | Impact |
|---|---|---|---|
| Interface | SPI (4 wires + CS/RST/BUSY/DIO) | UART (2 wires + AUX/M0/M1) | **Complete driver rewrite** |
| Library | RadioLib | Custom UART driver | RadioLib not compatible |
| Configuration | Registers (SF, BW, CR, power) | AT commands | Different setup flow |
| Sleep control | SPI command | M0/M1 pins + power-down | Different sleep sequence |
| RSSI/SNR | Available via SPI | Not available in transparent mode | Link quality metrics limited |
| Data rate | Configurable SF7–SF12 | Fixed by AT config | Less flexible |
| Addressing | None (raw LoRa) | Node ID (AT config) | Built-in addressing |

**Critical firmware impact:**
- The entire `LoRaManager` class must be rewritten for UART
- RadioLib library is NOT compatible with E22-400T22S
- RSSI/SNR readings require a different approach (E22 doesn't expose them in transparent mode)
- Adaptive link optimization (SF/TX power) requires AT command configuration, not runtime SPI control

### 4.3 Sensor Change: BME280 → BMP280

| Feature | BME280 | BMP280 | Impact |
|---|---|---|---|
| I2C Address | 0x77 (SDO→3V3) | 0x76 (SDO→GND) | Address conflict with MS5837? |
| Temperature | Yes | Yes | Same driver base |
| Humidity | Yes | **NO** | Humidity field will read 0 |
| Pressure | Yes | Yes | Same driver base |
| Registers | 0x88–0xA1, 0xE1–0xF2 | 0x88–0xA1, 0xE1–0xF2 | Mostly compatible |
| Power | ~2.7 µA @ 1 Hz | ~2.7 µA @ 1 Hz | Same |

**Critical firmware impact:**
- Humidity readings will be unavailable (BMP280 has no humidity sensor)
- Firmware must handle missing humidity gracefully (set to 0 or NaN)
- I2C address may conflict if MS5837 is also at 0x76 (need to verify BMP280 SDO pin state)

### 4.4 Battery Change: LiFePO4 → Li-ion

| Feature | LiFePO4 | Samsung INR18650-30Q | Impact |
|---|---|---|---|
| Nominal voltage | 3.2V | 3.7V | Different voltage curve |
| Full charge | 3.65V | 4.2V | Different CV voltage |
| Cutoff | 2.5V | 2.5–3.0V | Different low-voltage behavior |
| Energy density | ~90 Wh/kg | ~250 Wh/kg | Higher energy per cell |
| Cycle life | ~2000 cycles | ~500 cycles | Lower cycle life |
| Thermal | Very stable | Less stable | More thermal caution needed |

**Critical firmware impact:**
- `power_manager.cpp` voltage curve must be updated for Li-ion (4.2V full, 3.7V nominal, 3.0V cutoff)
- ADC calibration FSR changes (4.2V × 1:1 divider = 4.2V FSR, not 6.2V)
- Battery percentage calculation changes entirely
- Charging termination voltage changes (4.2V vs 3.65V)

### 4.5 Charger Change: CN3152 → CN3065

| Feature | CN3152 | CN3065 | Impact |
|---|---|---|---|
| Chemistry | LiFePO4 | Li-ion | Different termination voltage |
| Termination | 3.65V | 4.2V | Different CV point |
| Input | 4.4–6V | 4.5–6V | Similar |
| Charge current | PROG-set | PROG-set | Same concept |
| MPPT | Yes | No | Less efficient solar harvest |
| Package | SOT-23-5 | SOP-8 | Different footprint |

**Critical firmware impact:**
- Charging telemetry thresholds change (4.2V vs 3.65V)
- `isCharging()` detection may differ
- `getSolarVoltage()` calibration changes

---

## 5. Migration Checklist (Existing Firmware → Frozen Hardware)

### 5.1 Must-Change Files

| File | Change Required | Priority |
|---|---|---|
| `firmware/platformio.ini` | Change board from `esp32-s3-devkitc-1` to `esp32dev` | P0 |
| `firmware/include/hal_interface.h` | Complete pin reassignment for WROOM-32 | P0 |
| `firmware/src/lora_manager.h` | Rewrite radio interface (UART instead of SPI) | P0 |
| `firmware/src/lora_manager.cpp` | Complete rewrite (UART driver, not RadioLib) | P0 |
| `firmware/src/power_manager.cpp` | Update voltage curve for Li-ion (4.2V/3.7V/3.0V) | P0 |
| `firmware/src/telemetry_manager.cpp` | Remove humidity field handling (BMP280 has none) | P1 |
| `firmware/src/sensor_manager.cpp` | Update BMP280 I2C address (0x76) and registers | P1 |
| `firmware/src/config_manager.cpp` | Update defaults (865.5 MHz → 433.0 MHz, SF/power) | P1 |
| `firmware/test/mocks/RadioLib.h` | Replace with E22 UART mock | P1 |

### 5.2 New Files Required

| File | Purpose |
|---|---|
| `firmware/src/e22_driver.h` | E22-400T22S UART driver interface |
| `firmware/src/e22_driver.cpp` | E22-400T22S implementation (AT commands, transparent mode) |
| `firmware/src/e22_config.h` | AT command constants and configuration |
| `firmware/test/mocks/E22.h` | Mock E22 for native testing |
| `tests/e22_parity/` | E22 driver parity tests |

### 5.3 Files That Need No Change

| File | Reason |
|---|---|
| `firmware/src/fadcr_router.h/cpp` | Routing logic is platform-independent |
| `firmware/src/packet_manager.h/cpp` | Packet structure is platform-independent |
| `firmware/src/mesh_security.h/cpp` | Security logic is platform-independent |
| `firmware/src/link_adaptation.h` | Engine logic is platform-independent |
| `simulation/fadcr.py` | Simulation is platform-independent |
| `simulation/link_adaptation.py` | Simulation is platform-independent |
| `simulation/mesh_simulator.py` | Simulation is platform-independent |

---

## 6. Wiring Verification Checklist

Before power-on, verify:

- [ ] **No GPIO 6/7/8/11 connections** (SPI Flash)
- [ ] **GPIO 0, 2, 12 are LOW** at boot (strapping)
- [ ] **I2C pull-ups present** (4.7kΩ on SDA/SCL)
- [ ] **E22 M0/M1 are LOW** at boot (normal mode)
- [ ] **JSN-SR04T powered from VEXT** (not always-on rail)
- [ ] **GPS powered from VEXT** (not always-on rail)
- [ ] **Battery ADC divider: 100k/100k** (1:1 ratio)
- [ ] **Solar ADC divider: 200k/100k** (2:1 ratio)
- [ ] **Schottky diode orientation correct** (anode = solar, cathode = charger)
- [ ] **Polyfuse in series** (1A resettable)
- [ ] **DW01A/FS8205A on battery** (over-discharge protection)

---

## 7. Known Incompatibilities with Existing Firmware

| Issue | Severity | Resolution |
|---|---|---|
| RadioLib not compatible with E22-400T22S | **CRITICAL** | Write custom UART driver |
| Humidity unavailable (BMP280) | HIGH | Set humidity field to 0, document in telemetry |
| Li-ion voltage curve different | **CRITICAL** | Rewrite `power_manager.cpp` voltage map |
| ADC1 only (no ADC2 with WiFi) | MEDIUM | Ensure all ADC pins are ADC1 |
| Deep sleep RTC memory layout different | MEDIUM | Update sleep/wake code for WROOM-32 |
| RSSI/SNR not available from E22 | HIGH | Remove or estimate from E22 status register |
| Adaptive SF requires AT commands | HIGH | Implement AT command interface for runtime config |
| OTA partition layout changes | MEDIUM | Update partition table for 4MB flash |

---

## 8. Provisioning Commands (Serial Console)

| Command | Format | Example | Description |
|---|---|---|---|
| `NODE` | `NODE=BB01` | `NODE=BB07` | Set node ID |
| `FREQ` | `FREQ=433.0` | `FREQ=433.0` | Set LoRa frequency (MHz) |
| `TX` | `TX=300000` | `TX=300000` | Set TX interval (ms) |
| `ALARM` | `ALARM=30000` | `ALARM=30000` | Set alarm TX interval (ms) |
| `THRESH` | `THRESH=200` | `THRESH=200` | Set flood threshold (mm) |
| `PWR` | `PWR=22` | `PWR=22` | Set TX power (dBm) |
| `SF` | `SF=9` | `SF=9` | Set spreading factor (for AT config) |
| `SAVE` | `SAVE` | `SAVE` | Persist configuration to NVS |
| `STATUS` | `STATUS` | `STATUS` | Print current config + state |
| `RESET` | `RESET` | `RESET` | Factory reset |
| `AT` | `AT+RESET` | `AT+RESET` | E22 AT command pass-through |

---

## Appendix A: E22-400T22S AT Command Reference

| Command | Format | Description |
|---|---|---|
| `AT` | `AT` | Test connection (returns OK) |
| `AT+VERSION` | `AT+VERSION` | Get firmware version |
| `AT+ADDRESS` | `AT+ADDRESS=<id>` | Set node address (0–65535) |
| `AT+BAND` | `AT+BAND=<freq>` | Set frequency (410–525 MHz) |
| `AT+PARAMETER` | `AT+PARAMETER=<sf>,<bw>,<cr>` | Set air parameters |
| `AT+POWER` | `AT+POWER=<pwr>` | Set TX power (2–22 dBm) |
| `AT+UID` | `AT+UID` | Get module unique ID |
| `AT+RPC` | `AT+RPC=<role>` | Set role (0=slave, 1=master) |
| `AT+DMODE` | `AT+DMODE=<mode>` | Set data mode (0=transparent,1=fixed) |
| `AT+IPMODE` | `AT+IPMODE=<mode>` | Set IP mode (0=hex, 1=string) |
| `AT+RESET` | `AT+RESET` | Reset module |

---

## Appendix B: ESP32-WROOM-32 Deep Sleep Pins

| Pin | RTC GPIO | Wake Source | Function |
|---|---|---|---|
| GPIO 0 | RTC_GPIO11 | Yes | Strapping (must be LOW at boot) |
| GPIO 2 | RTC_GPIO12 | Yes | Strapping (must be LOW at boot) |
| GPIO 4 | RTC_GPIO10 | Yes | E22 AUX (can wake on LoRa RX) |
| GPIO 12 | RTC_GPIO15 | Yes | Strapping (must be LOW at boot) |
| GPIO 13 | RTC_GPIO14 | Yes | Free |
| GPIO 14 | RTC_GPIO16 | Yes | Free |
| GPIO 15 | RTC_GPIO13 | Yes | Free |
| GPIO 25 | RTC_GPIO6 | Yes | VEXT control (can toggle during sleep) |
| GPIO 26 | RTC_GPIO7 | Yes | E22 M1 (mode control) |
| GPIO 27 | RTC_GPIO17 | Yes | E22 M0 (mode control) |
| GPIO 32 | RTC_GPIO9 | Yes | Free |
| GPIO 33 | RTC_GPIO8 | Yes | Free |
| GPIO 16 | RTC_GPIO16 | Yes | UART2 RX (GPS TX) |
| GPIO 17 | RTC_GPIO17 | Yes | UART2 TX (GPS RX) |
| GPIO 36 | RTC_GPIO0 | Yes | Battery ADC |
| GPIO 39 | RTC_GPIO3 | Yes | Solar ADC |

**Recommended deep sleep wake sources:**
1. **Timer wake** (RTC timer) — primary wake for scheduled TX cycles
2. **GPIO 4 (E22 AUX)** — wake on LoRa RX (if E22 supports WOR mode)
3. **GPIO 16 (GPS)** — wake on GPS PPS (if GPS is active)

---

## Appendix C: BOM Cross-Reference (Frozen Hardware)

| # | Component | BOM Part | GPIO/Pins Used | Notes |
|---|---|---|---|---|
| 1 | ESP32-WROOM-32 DevKit | ESP32-WROOM-32 | All GPIO | Main MCU |
| 2 | EBYTE E22-400T22S | E22-400T22S | GPIO 13,14 (UART1 remapped), 4 (AUX), 26 (M1), 27 (M0) | 433 MHz LoRa |
| 3 | u-blox Neo-6M | NEO-6M | GPIO 16 (TX), 17 (RX optional) | GPS (V1 optional) |
| 4 | JSN-SR04T-2.0 | JSN-SR04T | GPIO 5 (TRIG), 18 (ECHO) | Water level |
| 5 | BMP280 | BMP280 | GPIO 21 (SDA), 22 (SCL) | Barometric pressure |
| 6 | MPU-6050 | MPU6050 | GPIO 21 (SDA), 22 (SCL) | IMU (shared I2C) |
| 7 | Samsung INR18650-30Q | 18650-30Q | GPIO 36 (ADC) | 3000mAh Li-ion |
| 8 | CN3065 Charger | CN3065 | — | Solar charging |
| 9 | DW01A + FS8205A | DW01A-FS8205A | — | Battery protection |
| 10 | 5W 6V Solar Panel | 5W-6V | GPIO 39 (ADC) | Power source |
| 11 | 433 MHz Antenna | 433-6dBi-SMA | Connected to E22 | RF antenna |
| 12 | SS14 Schottky | SS14 | Solar → CN3065 | Reverse blocking |
| 13 | 1A Polyfuse | MF-MSMF100 | VBAT → LDO | Overcurrent |
| 14 | 330Ω × 1 | — | GPIO 2 → LED | Status LED |
| 15 | 4.7kΩ × 2 | — | I2C bus | Pull-ups |
| 16 | 100kΩ × 2 | — | Battery ADC | 1:1 divider |
| 17 | 200kΩ + 100kΩ | — | Solar ADC | 2:1 divider |

---

**END OF HARDWARE INTEGRATION PACKAGE**
