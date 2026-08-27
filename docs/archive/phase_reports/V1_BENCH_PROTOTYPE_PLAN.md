# V1_BENCH_PROTOTYPE_PLAN — Phase E

**Date:** 2026-08-17 · **Author:** Independent Technical Auditor
**Goal:** build **ONE physical node** on the bench (breadboard, not carrier PCB) and close the HIL gap (P1-3) with measured evidence. The carrier PCB is **not** required for this phase (`docs/PCB_READINESS_AUDIT.md`).
**Basis:** `docs/hardware/BOM_FINAL.md` §3 bench list · `docs/hardware/ASSEMBLY_GUIDE.md` Stage A · `docs/hardware/HARDWARE_INTEGRATION_GUIDE.md` (bring-up checklist) · `firmware/include/hal_interface.h` (pin authority) · `docs/hardware/WIRING_DIAGRAMS.md`.

---

## 1. Hardware required (exact quantities, bench rig)

| # | Item | Qty | Source | Purpose |
|---|---|---|---|---|
| 1 | ESP32-S3 DevKitC-1 (esp32-s3-devkitc-1) | 1 | `BOM_FINAL.md` §3 | MCU (bench form of the frozen ESP32-S3) |
| 2 | Ebyte E22-900M30S (SX1262) module | 1 | `BOM_FINAL.md` row 3 | Radio (frozen selection) |
| 3 | SMA 865–868 MHz 3 dBi whip + pigtail | 1 | `BOM_FINAL.md` row 4 | Antenna |
| 4 | JSN-SR04T-2.0 waterproof ultrasonic | 1 | `BOM_FINAL.md` row 16 | Freeboard sensor |
| 5 | MPU6050 breakout (GY-521) | 1 | `BOM_FINAL.md` row 17 | IMU |
| 6 | LiFePO4 18650 3.2 V 3200 mAh (branded) | 2 | `BOM_FINAL.md` row 6 | Battery (parallel pack) |
| 7 | Battery PCM (2.5 V UVP) + spot-weld tabs | 1 | `BOM_FINAL.md` row 7 | Protection |
| 8 | CN3152 LiFePO4 charger board | 1 | `BOM_FINAL.md` row 10 | Solar-charge path (sun-sim later) |
| 9 | TPS61023 boost breakout (3.3 V) | 1 | `BOM_FINAL.md` row 9 | Battery→3.3 V rail |
| 10 | DMG2305 + 2N7002 + 10 k/1 k resistors | 1 set | `BOM_FINAL.md` row 12 | VEXT gate |
| 11 | Resistor kit (1 %, incl. 100 k, 200 k, 1 M, 2.2 k, 100 Ω) | 1 | `BOM_FINAL.md` row 13 | Dividers, I2C pull-ups |
| 12 | Bench PSU 0–6 V, 1 A, current-limited | 1 | `BOM_FINAL.md` §3 | First power-on, sleep source |
| 13 | µCurrent / µA-resolution ammeter | 1 | `BOM_FINAL.md` §3 | **The ≤ 30 µA sleep measurement** |
| 14 | Multimeter | 1 | `BOM_FINAL.md` §3 | Voltages/continuity |
| 15 | Breadboard + jumper wire kit | 1 | `BOM_FINAL.md` §3 | Prototyping |
| 16 | USB-C data cable | 2 | `BOM_FINAL.md` §3 | Provisioning/serial |
| 17 | Second radio module (from field kit) | 1 | `BOM_FINAL.md` §3 | 2-node link test |
| 18 | GPS module (ATGM336H/NEO-6M class) | 0 (optional) | `BOM_FINAL.md` §4 | Only if validating the V1.1 add-on |
| 19 | MS5837 probe + BME280 | **0 — do not buy yet** | `BOM_FINAL.md` P1-1 gate | G16/G17 drivers missing |

**Note:** rows 18–19 are optional/gated. The bench node validates the **firmware-supported** sensor set (ultrasonic + IMU + radio), which is exactly what `TEST_RESULTS.md` lists as unverified HIL items.

---

## 2. Wiring diagram (pin-level, per `hal_interface.h`)

```
                    ESP32-S3 DevKitC-1
                    ──────────────────
 SX1262 (E22-900M30S)                  JSN-SR04T-2.0
   NSS  ──► GPIO 8        (SPI CS)      TRIG ──► GPIO 6
   SCK  ──► GPIO 9        (SPI CLK)     ECHO ──► GPIO 7   ⚠ echo ≤ 3.3 V (divider if 5 V)
   MOSI ──► GPIO 10       (SPI MOSI)    VCC  ──► VEXT rail
   MISO ──► GPIO 11       (SPI MISO)    GND  ──► GND
   RST  ──► GPIO 12
   BUSY ──► GPIO 13                     MPU6050 (GY-521)
   DIO1 ──► GPIO 14                     SDA  ──► GPIO 4  (I2C, 2.2 kΩ pull-up to 3V3)
   VCC  ──► 3V3 (always-on)             SCL  ──► GPIO 5  (I2C, 2.2 kΩ pull-up to 3V3)
   GND  ──► GND                         VCC  ──► VEXT rail
   SMA  ──► whip antenna                AD0  ──► GND     (address 0x68)
                                        GND  ──► GND

 VEXT gate (DMG2305 high-side + 2N7002):
   GPIO 15 ──► 10 k ──► 2N7002 gate; 2N7002 drain ──► DMG2305 gate (1 k to 3V3)
   DMG2305 source ──► 3V3; drain ──► VEXT rail
   (HIGH on GPIO 15 = VEXT on — verify polarity on first power-up)

 ADC dividers:
   Battery+ ──► 100 k/100 k (1:1) ──► GPIO 2   (FSR 6.2 V)
   Solar+   ──► 200 k/100 k (2:1) ──► GPIO 1   (FSR 9.3 V)
```

**Breadboard power rails:** `3V3_ALWAYS` (PSU or boost output), `VEXT` (through the gate), `GND`. SX1262 + MPU6050 pull-ups on `3V3_ALWAYS`; sensors on `VEXT`.

---

## 3. Power path

```
Bench bring-up (first power):   USB-C ──► DevKitC-1 (onboard regulator, current-limited PSU
                                on 5V pin for the first boot — never raw bench voltage)

Battery path (to validate):     LiFePO4 3.2 V ──► PCM ──► 3 A PTC ──► TPS61023 ──► 3.3 V ALWAYS
                                      ▲                                    │
Solar/sun-sim:                  6 V/2 W panel (or PSU sun-sim) ──► SS34 ──► CN3152 ──► battery
```

- First power-on: **current-limited** (100 mA) per `ASSEMBLY_GUIDE.md`; confirm no latch/overcurrent.
- Measure with the multimeter at: battery (2.8–3.4 V window), boost output (3.3 V ± 3 %), VEXT on/off.
- Sleep-current measurement: µCurrent in series on the battery lead after the firmware deep-sleep test passes.

---

## 4. Firmware bring-up sequence (step-by-step)

1. **Build:** `cd firmware && python -m platformio run -e esp32s3-devkitc-1` → expect SUCCESS (RAM 9.4 %, Flash 13.9 % as of 2026-08-17, incl. G16/G17 drivers + FADCR router). Also run the native suite (`test\run_native_msvc.bat`) → **34/34** (20/20 → 27/27 G16/G17 → 34/34 FADCR).
2. **Flash:** `python -m platformio run -e esp32s3-devkitc-1 -t upload`; confirm banner + node ID at 115200 (`README.md`).
3. **No-sensor boot:** power with nothing attached → expect `FAULT_SENSOR|FAULT_IMU` in telemetry (G4 discipline: error, never "dry"). Log it.
4. **Ultrasonic:** attach JSN-SR04T → point at a known surface at a known distance; confirm `waterLevelMm` ≈ mount-height − distance within ±3 cm; verify fault bit clears.
5. **IMU:** attach GY-521 → confirm I2C 0x68 found; tilt the board 30° → confirm tilt ≈ 30° and alarm latch triggers (`HARDWARE_INTEGRATION_GUIDE.md` tilt test).
6. **Radio loopback (G5):** two nodes (bench node + second module on a second DevKitC-1, or the same module wired TX→RX with attenuator) → confirm TX at 865.5 MHz, RX payload with RSSI/SNR; log RSSI at 1 m, 10 m, 100 m (field-tests range objective ≥ 800 m LOS is a **field** item, not bench).
7. **Forwarding:** with two nodes + gateway log, confirm node A → node B → gateway multi-hop delivery (hops increments, dedup holds).
8. **Deep sleep + radio sleep:** confirm the node enters `esp_deep_sleep_start()` and wakes on RTC timer; confirm the SX1262 was commanded to sleep before sleep (serial trace shows `sleep()` path at `telemetry_manager.cpp:179`).
9. **Sleep-current measurement (the P1-3 headline):** µCurrent on battery lead across a full sleep cycle → record deep-sleep current. **Acceptance: ≤ 30 µA target** (`04_power_architecture.md`); anything above it becomes a measured finding that updates `docs/POWER_BUDGET_REVIEW.md`.
10. **Provisioning:** node ID / sim-mode / alarm threshold via serial parser (`README.md`); confirm two nodes with distinct IDs coexist.

---

## 5. Validation checklist

| Test | Method | Pass criteria | Status today |
|---|---|---|---|
| **GPS** (optional V1.1) | If add-on kit bought: module on GPIO 47/48 → `POS=` line + geofence INSIDE; without GPS: geofence stays UNKNOWN, never false breach | NMEA fix parse; no false breach | `[TESTED]` at parser level (native); **HIL pending** |
| **LoRa** | 2-node loopback + forwarding; RSSI/SNR logged | TX+RX at 865.5 MHz; forwarding increments hops; dedup drops repeats | firmware `[TESTED]` via mocks; **HIL pending** |
| **Sensor** | ultrasonic known-distance; IMU tilt; fault-bit behavior on disconnect | distance within ±3 cm; tilt ±3°; `FAULT_SENSOR`/`FAULT_IMU` on disconnect, never "dry" | `[TESTED]` native; **HIL pending** |
| **Power** | battery % vs multimeter within ±5 points after ADC cal; solar read + `charge=1` in sun | divider FSR math correct (battery 6.2 V, solar 9.3 V) | **HIL pending** (ADC attenuation 11 dB check) |
| **Deep sleep** | µCurrent across a sleep cycle; wake-on-RTC | **≤ 30 µA** measured (target); no reset loop; VEXT off in sleep | **HIL pending — the headline measurement** |
| **Brownout** | drain cell toward 2.8 V with PSU; confirm deep-sleep + minimal wake, no reset loop | no reset loop at threshold; PCM 2.5 V last resort | **HIL pending** |

**Exit criteria for Phase E:** rows LoRa/Sensor/Power/Deep sleep all green with **recorded measurements** (numbers, not just PASS), written back to `TEST_RESULTS.md` HIL section and `docs/POWER_BUDGET_REVIEW.md` classification column. This closes P1-3 for the bench scope; field HIL (range, waterproofing, solar soak) remains a field-trial item (`field-tests/README.md`).
