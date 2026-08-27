# PIN_MAPPING — Authoritative ESP32-S3 Pin Assignment

**Rev B0 · 2026-08-15 · Source of truth: `firmware/include/hal_interface.h` — do not rewire without editing it.**
Cross-checked against `docs/HARDWARE_INTEGRATION_GUIDE.md` §1 and `docs/hardware/03_pcb_block_diagram.md` §3. Conflicts are resolved **in favor of the firmware**.

---

## 1. Master pin table

| Function | GPIO | Bus/role | Rail | Direction | Firmware constant |
|---|---|---|---|---|---|
| SX1262 NSS (CS) | 8 | SPI0 | 3V3 always-on | Out | `HAL::LORA_NSS` |
| SX1262 SCK | 9 | SPI0 clock | 3V3 always-on | Out | `HAL::LORA_SCK` |
| SX1262 MOSI | 10 | SPI0 data | 3V3 always-on | Out | `HAL::LORA_MOSI` |
| SX1262 MISO | 11 | SPI0 data | 3V3 always-on | In | `HAL::LORA_MISO` |
| SX1262 RESET | 12 | control | 3V3 always-on | Out | `HAL::LORA_RESET` |
| SX1262 BUSY | 13 | control (RTC-capable) | 3V3 always-on | In | `HAL::LORA_BUSY` |
| SX1262 DIO1 | 14 | IRQ (RTC-capable, V1 wake) | 3V3 always-on | In | `HAL::LORA_DIO1` |
| JSN-SR04T TRIG | 6 | GPIO | **VEXT** | Out | `HAL::ULTRASONIC_TRIG` |
| JSN-SR04T ECHO | 7 | GPIO | **VEXT** | In | `HAL::ULTRASONIC_ECHO` |
| MPU6050 SDA | 4 | I2C0 | **VEXT** | Bidir | `HAL::I2C_SDA` |
| MPU6050 SCL | 5 | I2C0 clock | **VEXT** | Out | `HAL::I2C_SCL` |
| BME280 SDA | 4 | I2C0 (0x77) | 3V3 always-on | Bidir | (shared bus) |
| MS5837 probe SDA | 4 | I2C0 (0x76) | **VEXT** via 500 mA PTC | Bidir | (shared bus) |
| Battery ADC | 2 | ADC1_CH1 | — | In | `HAL::BATTERY_ADC` |
| Solar ADC | 1 | ADC1_CH0 | — | In | `HAL::SOLAR_ADC` |
| VEXT gate | 15 | control | — | Out (HIGH=ON) | `HAL::VEXT_CTRL` |
| **V1.1 —** enclosure switch | 16 | GPIO INPUT_PULLUP (LOW=closed) | always-on | In | `HAL::ENCLOSURE_SWITCH` |
| **V1.1 —** recovery LED | 18 | GPIO | always-on | Out | `HAL::RECOVERY_LED` |
| **V1.1 —** recovery buzzer | 21 | GPIO (via N-MOS) | always-on | Out | `HAL::RECOVERY_BUZZER` |
| **V1.1 —** GPS RX | 47 | UART1 RX | always-on | In | `HAL::GPS_UART_RX` |
| **V1.1 —** GPS TX | 48 | UART1 TX | always-on | Out | `HAL::GPS_UART_TX` |

**V1.1 pins are NOT in the frozen 13-pin map or V1 BOM** — firmware degrades gracefully when absent. See `BOM_FINAL.md` §4.

---

## 2. Buses & addresses

| Bus | Members | Address / config |
|---|---|---|
| SPI0 (radio) | SX1262 (NSS=8) | 8–10 MHz, short traces, no other SPI slaves |
| I2C0 | MPU6050 **0x68** · MS5837 **0x76** · BME280 **0x77** | No conflicts; BME280 SDO→3V3 selects 0x77. 2.2 kΩ pull-ups **at buoy end only**, 100 Ω series, 100 kHz for the 10 m probe |
| UART0 | USB-C (native USB CDC) | 115200 baud, provisioning console |
| UART1 | GPS (V1.1 only) | 9600 baud NMEA |

---

## 3. Power rails & ADC scaling (firmware-locked)

| Rail | Source | Feeds | Notes |
|---|---|---|---|
| BAT+ | 2× LiFePO4 parallel → PCM → 3 A PTC | boost input, charger output | 3.2 V nominal, 2.8 V cutoff (firmware) / 2.5 V (PCM) |
| 3V3 always-on | TPS61023 boost (PFM) | ESP32, SX1262, BME280, ADC dividers | LC filter (1 µH + 10 µF) on radio sub-rail |
| VEXT | 3V3 via DMG2305 P-MOS high-side | MPU6050, JSN-SR04T, MS5837 probe | **GPIO15 HIGH = ON** (needs N-MOS inverter stage — see `hardware/archive/README_V0.md` §3) |

**ADC dividers — ratio is firmware-locked (power_manager.h):**

| Channel | GPIO | Divider | Ratio | FSR | Firmware constant |
|---|---|---|---|---|---|
| Battery | 2 (ADC1_CH1) | 100 kΩ / 100 kΩ (or 1 MΩ / 1 MΩ) | 1:1 | 6.2 V | `6.2f / 4095.0f` |
| Solar | 1 (ADC1_CH0) | 200 kΩ / 100 kΩ (or 2 MΩ / 1 MΩ) | 2:1 | **9.3 V** | `9.3f / 4095.0f` |

> ⚠️ **Doc conflict resolved (2026-08-15, re-verified 2026-08-16):** the solar divider must be **2:1** (200 k/100 k or 2 M/1 M) to keep the 9.3 V FSR the firmware assumes — a 1:1 divider clips at 6.2 V while a cold panel reaches ~7.2 V Voc. `03_pcb_block_diagram.md` already shows 2 MΩ/1 MΩ (2:1); `HARDWARE_INTEGRATION_GUIDE.md` §1.3 was aligned to the 1 MΩ-class values on 2026-08-16. The *ratio* is mandatory; values are a leakage trade.

---

## 4. Wake sources (deep sleep)

| Wake | Pin | Firmware path |
|---|---|---|
| Timer | — | `esp_sleep_enable_timer_wakeup()` — primary wake, interval per energy state (5 min HEALTHY … 1 h CRITICAL) |
| GPIO ext0 (optional) | DIO1 = 14 (RTC-capable) | external radio interrupt wake; disabled by default |

All pins 0–21 are RTC-GPIO on ESP32-S3 — the map above keeps wake-capability available where needed.

---

## 5. Cross-check checklist (before first power-on)

- [ ] SX1262 wired to 8/9/10/11/12/13/14 exactly as §1 — one swapped SPI pin = dead radio
- [ ] I2C: SDA=4, SCL=5; pull-ups only at buoy end; 0x76/0x77/0x68 addresses verified by `I2C scan` at G5
- [ ] Battery divider 1:1, solar divider **2:1** — verify with DMM before connecting panel
- [ ] VEXT gate: GPIO15 HIGH must turn the rail ON (observe with DMM on the rail)
- [ ] JSN-SR04T ECHO measured ≤ 3.3 V (ESP32-S3 GPIOs are not 5 V tolerant)
- [ ] Probe port: 4-pin (VEXT/SDA/SCL/GND) + 100 Ω series + TVS + 500 mA PTC
