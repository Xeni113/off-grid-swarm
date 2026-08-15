# 03 — Carrier PCB Block Diagram — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/03_pcb_block_diagram.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] repo/build · [INFERRED] derived · [PROPOSED] design choice · [UNKNOWN] no evidence
**References:** `docs/DEPLOYMENT_ROADMAP.md` Phase 2 (custom PCB) · `firmware/include/hal_interface.h`

---

## 1. Board summary

| Parameter | Value |
|---|---|
| Board | Off-Grid Swarm carrier, Rev A0 |
| Size / layers | ~60 × 40 mm, 2-layer, 1.6 mm FR4 |
| Finish | ENIG (corrosion resistance) |
| Module | ESP32-S3-WROOM-1-N8 (8 MB flash) |
| Inputs | 6 V panel (2-pin), 2× LiFePO4 parallel (2-pin), USB-C (commissioning) |
| Outputs | 3.3 V always-on · Vext gated rail · SMA radio (via pigtail) · I2C probe port (4-pin) |
| Operating temp | −20 to +60 °C (Assam monsoon reality; LiFePO4 limits) |

---

## 2. PCB block diagram

```
  PANEL ──► [SS34 Schottky] ──► [6.8 V TVS] ──► [CN3152 charger] ──► BAT+ ──► [PCM + 3 A fuse] ──► BAT-
  (2-pin)          │                                    │                ▲
                   │                                    └── PROG ── R_prog(400 mA)
                   ▼
              [Panel ADC divider 2 MΩ/1 MΩ (2:1, FSR 9.3 V)] ──► GPIO1
              [Battery ADC divider 1 MΩ/1 MΩ (1:1, FSR 6.2 V)] ──► GPIO2

  BAT+ ──► [TPS61023 boost 3.3 V] ──► 3V3_ALWAYS rail
                        │
                        ├── 22 µF in · 10 µF out · 4.7 µH I_sat≥1A · FB divider
                        │
                        ├──► [100 nF] ESP32-S3-WROOM-1 (EN RC, USB-C ESD)
                        │        ├── SPI → SX1262 module (7 pins)
                        │        ├── I2C bus (SDA4/SCL5, 2.2 kΩ pull-ups, 100 Ω series)
                        │        ├── GPIO6/7 → ultrasonic header
                        │        └── GPIO15 → Vext gate
                        │
                        ├──► [LC filter] SX1262 VCC (radio-noise isolation)
                        │        └── SX1262: NSS8 SCK9 MOSI10 MISO11 RST12 BUSY13 DIO1(14)
                        │        └── SMA (TVS + pigtail to bulkhead)
                        │
                        └──► [DMG2305 P-MOSFET] ──► Vext rail
                                 (GPIO15 + 10k/1k gate divider)
                                 ├── 500 mA PTC ──► probe port (4-pin I2C + TVS)
                                 └── sensor headers: JSN-SR04T, MPU6050, BME280
                                     (BME280 on 3V3_ALWAYS: SDO→3V3 = 0x77)

  USB-C ──► [ESD + 500 mA PTC] ──► ESP32-S3 native USB (provisioning, serial)
```

---

## 3. Pin allocation (verified HAL map — unchanged)

| Function | Pin | Rail | Notes |
|---|---|---|---|
| SX1262 NSS / SCK / MOSI / MISO | 8 / 9 / 10 / 11 | always-on | SPI @ 8–10 MHz, short traces |
| SX1262 RST / BUSY / DIO1 | 12 / 13 / 14 | always-on | DIO1 = RX/TX interrupt, RTC wake-capable |
| JSN-SR04T TRIG / ECHO | 6 / 7 | Vext | echo level-shift check [UNKNOWN] |
| MPU6050 SDA / SCL | 4 / 5 | Vext | shared I2C bus |
| BME280 SDA / SCL | 4 / 5 | always-on | 0x77 (SDO→3V3) |
| MS5837 probe SDA / SCL | 4 / 5 | Vext (500 mA PTC) | 0x76, 10 m cable |
| Battery ADC | GPIO2 | ADC1_CH1 | 1:1 divider (1 MΩ/1 MΩ), FSR 6.2 V, 11 dB atten |
| Solar ADC | GPIO1 | ADC1_CH0 | **2:1 divider (2 MΩ/1 MΩ), FSR 9.3 V** — 1:1 clips at 6.2 V |
| Vext gate | GPIO15 | — | HIGH=ON (G6) |

I2C addresses: **MPU6050 0x68 · MS5837 0x76 · BME280 0x77** — no conflicts, verified against datasheet defaults.

---

## 4. Layout rules (2-layer discipline)

1. **Ground:** solid ground pour both layers; no slots under RF or boost; single-point star ground at battery return.
2. **RF:** SX1262 module + SMA pigtail on the same edge; 50 Ω trace (width for 1.6 mm FR4 ≈ 2.8 mm at 865 MHz) or keep the pigtail ≥ 5 mm clear of the antenna; no copper under the antenna whip.
3. **Boost:** inductor + input/output caps in a tight loop; keep the switch node short; FB divider close to IC; output rail LC (1 µH + 10 µF) feeding the radio rail only.
4. **ADC:** divider resistors close to ESP32 ADC pins; guard traces from digital switching; 100 nF filter cap at each ADC pin.
5. **I2C probe port:** series 100 Ω + TVS at the connector; pull-ups (2.2 kΩ) at the *buoy end only* for 10 m cable capacitance budget [INFERRED].
6. **Battery path:** thick traces (≥ 1 mm) from cell tabs to fuse to boost; Kelvin sense to ADC divider.
7. **Test points:** Vbat, 3V3, Vext, panel, GND — probe points for bring-up (G5) and sleep-current measurement (G9).
8. **Conformal coat:** mask all connectors/USB; coat everything else after assembly and test.

---

## 5. Design-for-test (see `13_manufacturing_plan.md`)

| Test | How | Gate |
|---|---|---|
| Power-on smoke | Bench supply on battery input, verify 3.3 V | G5 |
| Sleep current | µCurrent / power profiler across battery fuse | G9 |
| I2C scan | All three addresses on bus | G5 |
| RF loopback | Node↔node range on bench, RSSI/SNR | G5/G14 |
| Charging | Panel sim (bench PSU 6 V) → cell voltage rise | G5 |
| 14-day soak | Battery + solar, telemetry intact | Milestone B |
