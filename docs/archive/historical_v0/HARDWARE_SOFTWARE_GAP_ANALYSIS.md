# Hardware–Software Integration Audit — Off-Grid Swarm V0

> **HISTORICAL SNAPSHOT (2026-08-13) — AUDITED 2026-08-16.** Claims herein that no longer hold: firmware default is 865.5 MHz (not 915.0), serial provisioning exists, GPS driver ships (hardware optional), and the V1 package (`docs/hardware/`) supersedes the V0 BOM. See `docs/CONTRADICTION_REPORT.md` and `docs/CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md` for the current state.

**Date:** 2026-08-13
**Scope:** Every hardware assumption in `firmware/`, every hardware artifact in `hardware/`, and the actual compile/usage state of every driver. No firmware was modified.
**Evidence tags:** [VERIFIED] = confirmed from repository content or a live build/run · [INFERRED] = derived logically · [UNKNOWN] = cannot be determined from the repository.

---

## 1. Hardware assumed by the firmware

All pin assumptions live in `firmware/include/hal_interface.h` (ESP32 branch, lines 14-27) and are matched exactly by the wiring reference in `hardware/archive/README_V0.md` §2. [VERIFIED — pin-by-pin comparison]

| Peripheral | Interface | Pins (firmware ↔ hardware doc) | Assumption |
|---|---|---|---|
| SX1262 LoRa | SPI | NSS 8, SCK 9, MOSI 10, MISO 11, RST 12, BUSY 13, DIO1 14 | 3.3V logic, blocking TX/RX via DIO1-less polling |
| MPU6050 IMU | I2C | SDA 4, SCL 5 | VCC on switchable Vext rail; 0x68 address |
| JSN-SR04T-2.0 ultrasonic | GPIO | TRIG 6, ECHO 7 | VCC on Vext rail; 3.3V echo compatible; 3 m mounting height (`sensor_manager.cpp:41`) |
| Battery monitor | ADC | BATTERY_ADC 2 | 100k/100k divider → 6.2 V FSR (`power_manager.h:15`) |
| Solar monitor | ADC | SOLAR_ADC 1 | 200k/100k divider → 9.3 V FSR (`power_manager.h:16`) |
| Vext power gate | GPIO | VEXT_CTRL 15 | P-MOSFET high-side switch, active-**HIGH** enable in code |
| Battery chemistry | — | — | LiFePO4, full 3.40 V / cutoff 2.80 V curve (`power_manager.cpp:59-71`) |
| RF band | — | — | 915.0 MHz default (`config_manager.cpp:18`) |

**Additional assumed hardware with no firmware presence:** none beyond the above — the firmware has no LED, button, GPS, storage, or second radio expectations (the "Blink LED or halt" comment at `main.cpp:29` is not backed by any LED pin or blink code [VERIFIED]).

## 2. Hardware actually implemented

**Only documentation exists.** `hardware/` contains three markdown files: block diagram, wiring reference, P-MOSFET gate circuit sketch, and a BOM (`hardware/archive/bill_of_materials_V0.md`, ~$33.75/node). [VERIFIED — directory inventory]

- No schematic files (no `.kicad_sch`, `.sch`, `.brd`, Gerbers), no PCB layout, no enclosure design files, no photos.
- Roadmap Phase 1 (breadboard assembly, electrical verification, sleep-current measurement, sensor calibration) is **unchecked** (`docs/roadmap.md:16-24`).
- Roadmap Phase 2 (custom PCB, CN3152 charger integration, IP68 enclosure) is **unchecked** (`docs/roadmap.md:26-39`).
- `field-tests/` contains only a protocol description and a blank log template — zero field results [VERIFIED].
- **No evidence any node has ever been assembled or powered** [UNKNOWN → no evidence of the contrary exists either].

## 3. Sensors: simulated vs real

| Sensor | Real implementation | Simulated implementation | Which runs by default |
|---|---|---|---|
| JSN-SR04T water level | `SensorManager::readSensors()` ESP32 branch — `pulseIn` trigger/echo, 30 ms timeout (`sensor_manager.cpp:76-112`) | Sine-wave water level, 150–600 mm (`sensor_manager.cpp:53-58`) | **Simulated** — `simulatedMode=true` default (`config_manager.cpp:26`) short-circuits `begin()` (`sensor_manager.cpp:22-27`) |
| MPU6050 tilt + temp | I2C init (`sensor_manager.cpp:30-48`), accel/gyro read + `calculateTilt` (`sensor_manager.cpp:114-143, 66-79`) | Fixed 0.5° sway (`sensor_manager.cpp:60`) | **Simulated** (same gate) |
| Battery voltage | `analogRead(BATTERY_ADC)` (`power_manager.cpp:32`) | Mock 3.32 V → 2.8 V sawtooth (`power_manager.cpp:36-39`) | **Real on ESP32** (always reaches real ADC — not gated by `simulatedMode`) |
| Solar voltage | `analogRead(SOLAR_ADC)` (`power_manager.cpp:77`) | Mock day/night sine (`power_manager.cpp:81-85`) | Real on ESP32 but **never called** (dead code) |

Key truth: on a real board, water level and tilt are **simulated by default**; battery is the only genuinely real sensor reading, and it is uncalibrated (single constant, no attenuation config [VERIFIED `power_manager.h:15`]).

## 4. Drivers: do they compile, and are they used?

Compile status is from an actual `pio run -e esp32s3-devkitc-1` (full toolchain, framework compiled in ~98 s) [VERIFIED]. **Disclosure: as-shipped the target does not build** — two one-line code errors (`lora_manager.cpp:140` mock-only call; `config_manager.cpp:30` `String`→`std::string`) — so "compiles" below means "compiled cleanly in the verified build after those two known fixes, which are not hardware-related."

| Driver / API | Compiles | Used | Where / status |
|---|---|---|---|
| Arduino core (GPIO, `analogRead`, `pulseIn`, `delay`) | ✅ | ✅ | Everywhere |
| RadioLib `SX1262` (`begin`/`transmit`/`startReceive`/`getPacketLength`/`readData`) | ✅ | ✅ | `lora_manager.cpp:18-72` — real, wired |
| Adafruit MPU6050 + Adafruit Unified Sensor | ✅ | ✅ (unreachable by default) | `sensor_manager.cpp:30-48, 114-143` — compiled, but simulated-mode gate means it never executes on a default boot |
| ArduinoJson v7 | ✅ | ✅ | `packet_manager.cpp` (all four serialize/deserialize) |
| `Preferences` (NVS) | ✅ | ✅ (target-side compile error at `config_manager.cpp:30` as-shipped) | `config_manager.cpp:31-57` |
| `esp_sleep_*` (timer + ext0 + `esp_deep_sleep_start`) | ✅ | ❌ **never used** | Only inside `enterDeepSleep()` (`power_manager.cpp:101-119`) — zero call sites |
| `Wire` (I2C) | ✅ (header) | ❌ **never used at app level** | `Wire.begin()` never called anywhere [VERIFIED grep]; `Adafruit_MPU6050::begin` may self-initialize I2C [INFERRED — not provable from repo] |
| Solar ADC path (`analogRead(SOLAR_ADC)`, `isCharging`) | ✅ | ❌ **never used** | `power_manager.cpp:73-91` — zero call sites |
| `setPeripheralPower(false)` (rail OFF) | ✅ | ❌ **never used** | Only reached from dead `enterDeepSleep()`; the OFF path is unreachable in production |
| Vext rail ON | ✅ | ✅ | Boot + every collection (`telemetry_manager.cpp:37, 99`) — **never turned off** |

## 5. Integration gaps and discrepancies

### CRITICAL

1. **The firmware cannot build against its own hardware target as-shipped.** `lora_manager.cpp:139-141` compiles a test-only mock call (`mockInjectReceivedPacket`) into the ESP32 binary; `config_manager.cpp:30` assigns Arduino `String` to `std::string`. [VERIFIED — both reproduced by `pio run`]. Not hardware per se, but it blocks every hardware integration test.

### HIGH

2. **Vext gate logic is inverted between hardware doc and firmware.** The hardware sketch says GPIO 15 **LOW = MOSFET ON** (rail powered), **HIGH = OFF** (`hardware/archive/README_V0.md` §3). The firmware does `digitalWrite(VEXT_CTRL, enable ? HIGH : LOW)` with "HIGH = enable" (`power_manager.cpp:14-15, 27-29`). Built as drawn: firmware's "power on" turns the rail **off** (sensors dead, `readSensors` fails), and "power off" leaves it **on** (parasitic drain). The doc itself flags the uncertainty ("Pin logic should be adjusted depending on target MOSFET choice"), but no resolved polarity exists anywhere. [VERIFIED contradiction]

3. **Documented power architecture is likely non-functional for the chosen board.** Block diagram: LiFePO4 18650 (3.2 V nominal, 2.8 V cutoff per firmware) → directly into "ESP32-S3 DevKitC-1 with active LDO" (`hardware/archive/README_V0.md` §1). DevKitC-1 boards' 3.3 V regulators (typical AMS1117-class LDOs) need ≥ ~3.5–4.4 V input; a 3.2 V cell cannot regulate through them, and no boost converter appears anywhere. [INFERRED — exact regulator on the unspecified board variant is UNKNOWN from the repo] If true, the node browns out early in discharge and the firmware's 2.8 V cutoff is unreachable.

4. **Sleep is impossible even if wired.** SX1262 VCC is connected to always-on 3.3 V, not the switched rail (`hardware/archive/README_V0.md` §2.1 vs §2.2-2.3), and the firmware never puts the radio to sleep (continuous `startReceive`, `lora_manager.cpp:23`). So even after `enterDeepSleep()` is hooked up, the radio dominates sleep current — the roadmap's "< 20 µA" target (`docs/roadmap.md:20`) is not achievable with the current wiring/design. [VERIFIED wiring + code]

5. **Sensor failures are silent and misread as "no flood".** Echo timeout → `_waterLevelMm = 0` with `success=false` (`sensor_manager.cpp:106-112`), and the caller discards the return value (`telemetry_manager.cpp:91`). A disconnected ultrasonic sensor reports a dry riverbed. [VERIFIED]

### MEDIUM

6. **ADC divider values are assumed, not documented.** Firmware assumes 100k/100k (battery, 6.2 V FSR) and 200k/100k (solar, 9.3 V FSR) (`power_manager.h:15-16`); the hardware docs specify no divider circuit and the BOM lists only "10k, 1k, 100k" resistors (`hardware/archive/bill_of_materials_V0.md` row 9). A builder following the docs cannot reproduce the calibrated FSR. [VERIFIED gap]

7. **Battery curve top (3.40 V = 100%) vs charger termination (3.65 V).** CN3152 terminates at 3.65 V (`hardware/archive/bill_of_materials_V0.md` row 7) but firmware reports 100% from 3.40 V (`power_manager.cpp:60`) — the curve saturates before the charger stops, hiding the top 250 mV of charge. Cosmetic for telemetry, misleading for battery-health reporting. [VERIFIED]

8. **915 MHz antenna + module vs the deployment band.** BOM specifies an SMA 915 MHz antenna and the SX1262 module's 868/915 MHz bands (`hardware/archive/bill_of_materials_V0.md` rows 2, 12); firmware defaults to 915 MHz (`config_manager.cpp:18`). For an India (865–867 MHz) deployment this is likely non-compliant and un-tunable via software alone without a matching antenna. [VERIFIED docs; regulatory claim INFERRED]

9. **Ultrasonic echo level compatibility is unaddressed.** The doc notes JSN-SR04T-2.0 runs at 3.0–5.5 V and "needs 5V or 3.3V depending on model" (`hardware/archive/README_V0.md` §2.3) but never addresses whether the echo line can exceed 3.3 V; ESP32-S3 GPIOs are not 5 V tolerant. Whether the specified variant echoes at 3.3 V is [UNKNOWN]. If 5 V, the echo pin needs a divider the docs don't show.

### LOW

10. **"Blink LED or halt" is fictional.** `main.cpp:29` comments about blinking an LED on init failure; no LED pin exists in `hal_interface.h` and no blink code exists. [VERIFIED]
11. **`PowerManager::begin()` "Start with power off" comment vs the inverted polarity** — same root cause as #2; listed separately because even the intent (off at boot) executes the opposite action on the documented circuit. [VERIFIED]

## 6. Hardware that is planned but entirely missing

- **CN3152 solar charger** — BOM + block diagram only; no board design, no firmware hookup for its status pins (charge/ready), no way for `isCharging()` to know anything but ADC math.
- **Solar panel wiring** — no connector spec, no panel mounting.
- **Custom PCB** (`docs/roadmap.md` Phase 2) — no files.
- **IP68 enclosure** — BOM item only; no design files.
- **Any power measurement** — no sleep/active current data exists anywhere.

## 7. UNKNOWNs (no evidence in the repository)

- The exact ESP32-S3 board variant and its regulator dropout (drives gap #3).
- Whether the specified JSN-SR04T echoes at 3.3 V or 5 V (gap #9).
- Actual ADC accuracy / divider component tolerances on a real board.
- Real LoRa range under monsoon vegetation, water vapor, and terrain.
- Whether any physical node has ever been assembled.

## Appendix — Verification recap

| Check | Result |
|---|---|
| Pin-by-pin firmware ↔ hardware-doc comparison (`hal_interface.h` vs `hardware/archive/README_V0.md` §2) | All 13 pins match exactly |
| ESP32 build (as-shipped) | Fails: `lora_manager.cpp:140`, `config_manager.cpp:30` |
| ESP32 build (two known non-hardware fixes) | Succeeds: RAM 6.5%, Flash 11.0% — all drivers compile |
| Driver usage grep | `Wire.begin`, `esp_sleep_*`, solar ADC, `setPeripheralPower(false)` have zero production call sites |
| Hardware artifact inventory | Docs only — no schematic/PCB/enclosure files, no field logs |
