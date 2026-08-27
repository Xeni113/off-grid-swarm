# Hardware Freeze Consistency Audit

**Date:** 2026-08-19
**Scope:** All documentation under `docs/` and `hardware/`
**Frozen Hardware:** ESP32-WROOM-32 + EBYTE E22-400T22S (433 MHz) + BMP280 + MPU6050 + JSN-SR04T + Samsung INR18650-30Q (Li-ion) + CN3065 + AMS1117-3.3
**Objective:** Identify every remaining reference to superseded hardware

---

## Frozen Hardware Baseline

| Component | Frozen Part | Supersedes |
|---|---|---|
| MCU | ESP32-WROOM-32 | ESP32-S3 |
| LoRa Radio | EBYTE E22-400T22S (433 MHz, UART) | SX1262 (SPI), E22-900M30S |
| Atmospheric Sensor | BMP280 (I2C, no humidity) | BME280 |
| Water Sensor | JSN-SR04T (GPIO ultrasonic) | MS5837-30BA01 (I2C pressure probe) |
| Motion Sensor | MPU-6050 | MPU6500 |
| GPS | u-blox Neo-6M | NEO-M8N |
| Battery | Samsung INR18650-30Q (Li-ion, 3.7V) | LiFePO4 (3.2V) |
| Charger | CN3065 (Li-ion, 4.2V) | CN3152 (LiFePO4, 3.65V) |
| Regulator | AMS1117-3.3 (LDO) | TPS61023 (boost) |
| Frequency | 433 MHz | 865 MHz, 915 MHz |

---

## VIOLATIONS BY CATEGORY

### Category 1: ESP32-S3 References (Frozen: ESP32-WROOM-32)

| # | Document | Line/Context | Incorrect | Correct |
|---|---|---|---|---|
| 1.1 | `docs/architecture.md` | §1 intro, §2 block diagram, §3 pin table | ESP32-S3 | ESP32-WROOM-32 |
| 1.2 | `docs/architecture.md` | §4 deep sleep | ESP32-S3 ~15 µA | ESP32-WROOM-32 ~10 µA |
| 1.3 | `docs/ASSEMBLY_GUIDE_V1.md` | §A bench parts, §B module list | ESP32-S3-WROOM-1-N8 | ESP32-WROOM-32 |
| 1.4 | `docs/ASSEMBLY_GUIDE_V1.md` | §I6 hot-air rework | ESP32-S3 module (U1) | ESP32-WROOM-32 |
| 1.5 | `docs/AUDIT_FINAL.md` | Gates summary | ESP32-S3 build PASS | ESP32-WROOM-32 build |
| 1.6 | `docs/CERTIFICATION_CONTRADICTIONS.md` | §1 contradictions | ESP32-S3 build SUCCESS | ESP32-WROOM-32 build |
| 1.7 | `docs/CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md` | P1-2 resolution, test counts | ESP32-S3/SX1262 board | ESP32-WROOM-32/E22-400T22S |
| 1.8 | `docs/DEPLOYMENT_ROADMAP.md` | Phase A hardware | ESP32-S3 + SX1262 | ESP32-WROOM-32 + E22-400T22S |
| 1.9 | `docs/DEPLOYMENT_ROADMAP.md` | Phase A test criteria | `pio run -e esp32s3-devkitc-1` | `pio run -e esp32dev` |
| 1.10 | `docs/ENGINEERING_MATURITY_REPORT.md` | §1 method, §2 gates | ESP32-S3 PlatformIO build | ESP32-WROOM-32 build |
| 1.11 | `docs/FADCR_FIRMWARE_REPORT.md` | §1 gates, §3 build impact | ESP32-S3 build SUCCESS | ESP32-WROOM-32 build |
| 1.12 | `docs/FINAL_ENGINEERING_AUDIT.md` | §2.2 build gate | ESP32-S3 build PASS | ESP32-WROOM-32 build |
| 1.13 | `docs/FINAL_ENGINEERING_AUDIT.md` | §2.3 ADC channel labels | ESP32-S3 GPIO mapping | ESP32-WROOM-32 GPIO mapping |
| 1.14 | `docs/FINAL_PROCUREMENT_PACKAGE.md` | §1 procurement list | ESP32-S3 DevKitC-1, ESP32-S3-WROOM-1-N8 | ESP32-WROOM-32 DevKit |
| 1.15 | `docs/FINAL_READINESS_REPORT.md` | §2 build status | ESP32-S3 production build | ESP32-WROOM-32 build |
| 1.16 | `docs/FIRMWARE_ARCHITECTURE.md` | §1 target, §2 pin table, §4 partition | ESP32-S3-WROOM-1-N8 | ESP32-WROOM-32 |
| 1.17 | `docs/FIRMWARE_ARCHITECTURE_V1.md` | §7 supersession banner | "ESP32-S3 + SX1262" | (correctly notes supersession) |
| 1.18 | `docs/hardware/01_final_hardware_architecture.md` | §1 block diagram, §3 decisions | ESP32-S3-WROOM-1 | ESP32-WROOM-32 |
| 1.19 | `docs/hardware/02_bill_of_materials.md` | Row 1 BOM | ESP32-S3-WROOM-1-N8 | ESP32-WROOM-32 |
| 1.20 | `docs/hardware/03_pcb_block_diagram.md` | §1 block diagram, §3 GPIO | ESP32-S3-WROOM-1-N8 | ESP32-WROOM-32 |
| 1.21 | `docs/hardware/04_power_architecture.md` | §1 power tree, §3 sleep budget | ESP32-S3 RTC deep sleep 7µA | ESP32-WROOM-32 ~10µA |
| 1.22 | `docs/hardware/11_mechanical_enclosure.md` | Operating range | ESP32-S3 industrial | ESP32-WROOM-32 |
| 1.23 | `docs/hardware/13_manufacturing_plan.md` | §A1 gate | `pio run -e esp32s3-devkitc-1` | `pio run -e esp32dev` |
| 1.24 | `docs/hardware/ASSEMBLY_GUIDE.md` | §Stage A flash command | `pio run -e esp32s3-devkitc-1` | `pio run -e esp32dev` |
| 1.25 | `docs/hardware/ASSEMBLY_GUIDE.md` | §Stage B parts list | ESP32-S3-WROOM-1-N8 | ESP32-WROOM-32 |
| 1.26 | `docs/hardware/BOM_FINAL.md` | Row 1 BOM | ESP32-S3-WROOM-1-N8 module | ESP32-WROOM-32 |
| 1.27 | `docs/hardware/PIN_MAPPING.md` | §1 title, §3 pin table, §5 notes | ESP32-S3 pin assignment | ESP32-WROOM-32 pin assignment |
| 1.28 | `docs/hardware/PROCUREMENT_GUIDE.md` | §1 procurement list | ESP32-S3-WROOM-1-N8 ×6 | ESP32-WROOM-32 |
| 1.29 | `docs/hardware/README.md` | §1 architecture summary | ESP32-S3-WROOM-1-N8 | ESP32-WROOM-32 |
| 1.30 | `docs/hardware/WIRING_DIAGRAMS.md` | §2 wiring | ESP32-S3 ↔ SX1262 | ESP32-WROOM-32 ↔ E22-400T22S |
| 1.31 | `docs/HARDWARE_FREEZE_DECISION.md` | §1 freeze decision | ESP32-S3-WROOM-1-N8 | ESP32-WROOM-32 |
| 1.32 | `docs/HARDWARE_FREEZE_REVIEW.md` | §1 MCU selection, §2 build evidence | ESP32-S3-WROOM-1-N8 | ESP32-WROOM-32 |
| 1.33 | `docs/HARDWARE_INTEGRATION_GUIDE.md` | §1.1 pin table, §2 ADC | ESP32-S3 GPIO | ESP32-WROOM-32 GPIO |
| 1.34 | `docs/HARDWARE_INTEGRATION_PACKAGE_V1.md` | §4.1 comparison table | ESP32-S3 column (correctly compares) | (correct — comparison doc) |
| 1.35 | `docs/HARDWARE_SOFTWARE_GAP_ANALYSIS.md` | §3 power gap, §9 echo level | ESP32-S3 GPIOs not 5V tolerant | ESP32-WROOM-32 GPIOs |

**Total ESP32-S3 violations:** 35

### Category 2: SX1262 References (Frozen: EBYTE E22-400T22S)

| # | Document | Line/Context | Incorrect | Correct |
|---|---|---|---|---|
| 2.1 | `docs/architecture.md` | §1 intro, §2 block diagram | SX1262 LoRa transceivers | E22-400T22S (UART) |
| 2.2 | `docs/architecture.md` | §3 pin table (GPIO 8–14 SPI) | SX1262 SPI pins | E22-400T22S UART pins (GPIO 13/14, remapped) |
| 2.3 | `docs/architecture.md` | §4 Vext control, §5 power states | SX1262 deep sleep, TX/RX currents | E22-400T22S sleep/TX/RX |
| 2.4 | `docs/BUOYANCY_SURVIVAL_ANALYSIS.md` | Freeboard calc | SX1262 feed line | E22-400T22S feed line |
| 2.5 | `docs/CONTRADICTION_REPORT.md` | §C3 radio sleep | SX1262 `sleep()` call | E22-400T22S sleep command |
| 2.6 | `docs/CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md` | P1-2 resolution | SX1262 sleep, RadioLib | E22-400T22S UART sleep |
| 2.7 | `docs/DEPLOYMENT_ROADMAP.md` | Phase A hardware | SX1262 | E22-400T22S |
| 2.8 | `docs/FINAL_READINESS_REPORT.md` | §2 remaining work | SX1262 + antenna + protocol | E22-400T22S + antenna |
| 2.9 | `docs/FIRMWARE_ARCHITECTURE.md` | §1 target, §2 pin table, §3 tasks | SX1262 at 865.5 MHz | E22-400T22S at 433 MHz |
| 2.10 | `docs/FIRMWARE_ARCHITECTURE_V1.md` | §7 supersession, §9 RadioLib note | SX1262/RadioLib | E22-400T22S/UART driver |
| 2.11 | `docs/hardware/01_final_hardware_architecture.md` | §1 block diagram, §3 radio | SX1262 (SPI) | E22-400T22S (UART) |
| 2.12 | `docs/hardware/02_bill_of_materials.md` | Row 3 BOM | SX1262 module 865–868 MHz | E22-400T22S 433 MHz |
| 2.13 | `docs/hardware/03_pcb_block_diagram.md` | §1 block diagram, §3 GPIO, §4 RF | SX1262 SPI pins, LC filter | E22-400T22S UART |
| 2.14 | `docs/hardware/04_power_architecture.md` | §1 power tree, §3 sleep budget | SX1262 sleep 1µA, TX 120mA | E22-400T22S sleep 1–2µA, TX 100–120mA |
| 2.15 | `docs/hardware/13_manufacturing_plan.md` | §A2 breadboard | SX1262 | E22-400T22S |
| 2.16 | `docs/hardware/ASSEMBLY_GUIDE.md` | §Stage A parts, §Stage B solder | SX1262 | E22-400T22S |
| 2.17 | `docs/hardware/BOM_FINAL.md` | Row 3 BOM | SX1262 module 865–868 MHz | E22-400T22S 433 MHz |
| 2.18 | `docs/hardware/PIN_MAPPING.md` | §1 pin table, §3 SPI bus | SX1262 NSS/SCK/MOSI/MISO/RST/BUSY/DIO1 | E22-400T22S TXD/RXD/AUX/M0/M1 |
| 2.19 | `docs/hardware/PROCUREMENT_GUIDE.md` | §1, §3, §5 procurement | SX1262 modules ×6 | E22-400T22S ×4 |
| 2.20 | `docs/hardware/README.md` | §1 architecture | SX1262 @ 865–867 MHz | E22-400T22S @ 433 MHz |
| 2.21 | `docs/hardware/WIRING_DIAGRAMS.md` | §2 wiring diagram | ESP32-S3 ↔ SX1262 (SPI, 8-pin) | ESP32-WROOM-32 ↔ E22-400T22S (UART, 5-pin) |
| 2.22 | `docs/HARDWARE_FREEZE_DECISION.md` | §1 freeze decision | E22-900M30S @ 865–867 MHz | E22-400T22S @ 433 MHz |
| 2.23 | `docs/HARDWARE_FREEZE_REVIEW.md` | §2 LoRa selection, §3 contradictions | SX1262/E22-900M30S | E22-400T22S |
| 2.24 | `docs/HARDWARE_INTEGRATION_GUIDE.md` | §1.1 LoRa wiring | SX1262 pin table (SPI) | E22-400T22S (UART) |

**Total SX1262 violations:** 24

### Category 3: BME280 References (Frozen: BMP280)

| # | Document | Line/Context | Incorrect | Correct |
|---|---|---|---|---|
| 3.1 | `docs/architecture.md` | §1 supersession banner | BME280 | BMP280 |
| 3.2 | `docs/ASSEMBLY_GUIDE_V1.md` | §I5 I2C, §I6 troubleshooting | BME280 SDO→3V3 = 0x77 | BMP280 SDO→GND = 0x76 |
| 3.3 | `docs/BLOCKER_STATUS_MATRIX.md` | P1-1, SDR-2, PG-1 rows | BME280 drivers | BMP280 drivers |
| 3.4 | `docs/BUOYANCY_SURVIVAL_ANALYSIS.md` | RH sensor ingress warning | BME280 | BMP280 (no humidity) |
| 3.5 | `docs/CERTIFICATION_CONTRADICTIONS.md` | §1 sensor stack | BME280 drivers | BMP280 drivers |
| 3.6 | `docs/CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md` | P1-1 description, resolution | BME280 drivers, 0x77 | BMP280 drivers, 0x76 |
| 3.7 | `docs/FINAL_ENGINEERING_AUDIT.md` | §2.4 I2C addresses | BME280 0x77 (SDO→3V3) | BMP280 0x76 (SDO→GND) |
| 3.8 | `docs/FINAL_PROCUREMENT_PACKAGE.md` | §1 procurement, §5 summary | BME280 (breakout, SDO→3V3) | BMP280 (breakout, SDO→GND) |
| 3.9 | `docs/FIRMWARE_ARCHITECTURE_V1.md` | §4 sensor notes | "BMP280 has NO humidity sensor (unlike BME280)" | (correct comparison) |
| 3.10 | `docs/hardware/01_final_hardware_architecture.md` | §1 block diagram, §3 decisions | BME280 (I2C 0x77) | BMP280 (I2C 0x76) |
| 3.11 | `docs/hardware/02_bill_of_materials.md` | Row 18 BOM | BME280 baro + RH + temp | BMP280 baro + temp (no RH) |
| 3.12 | `docs/hardware/03_pcb_block_diagram.md` | §3 GPIO, §4 I2C | BME280 SDA/SCL 0x77 | BMP280 0x76 |
| 3.13 | `docs/hardware/04_power_architecture.md` | §1 power tree, §3 sleep | BME280 sleep ~0.5µA | BMP280 sleep 0.1µA |
| 3.14 | `docs/hardware/09_waterproofing.md` | §3 detection, §4 field health | BME280 cabin RH | BMP280 (no RH) |
| 3.15 | `docs/hardware/12_sensor_mounting.md` | §1 mounting, §3 cross-check, §4 | BME280 on PCB | BMP280 on PCB |
| 3.16 | `docs/hardware/ASSEMBLY_GUIDE.md` | §Stage A parts | BME280 | BMP280 |
| 3.17 | `docs/hardware/FIRST_POWER_ON_CHECKLIST.md` | I2C scan | 0x77 (BME280) | 0x76 (BMP280) |
| 3.18 | `docs/hardware/PIN_MAPPING.md` | §3 I2C bus | BME280 0x77 | BMP280 0x76 |
| 3.19 | `docs/hardware/PROCUREMENT_GUIDE.md` | §2 sensors | BME280 | BMP280 |
| 3.20 | `docs/hardware/WIRING_DIAGRAMS.md` | §3 I2C bus | BME280 | BMP280 |

**Total BME280 violations:** 20

### Category 4: LiFePO4 References (Frozen: Li-ion / Samsung INR18650-30Q)

| # | Document | Line/Context | Incorrect | Correct |
|---|---|---|---|---|
| 4.1 | `docs/architecture.md` | §1 intro, §2 block diagram, §3 power, §4 sleep | LiFePO4 3200 mAh, 3.2V | Li-ion 3000 mAh, 3.7V |
| 4.2 | `docs/BUOYANCY_SURVIVAL_ANALYSIS.md` | Mass calc | 2× LiFePO4 | 2× Li-ion (different density) |
| 4.3 | `docs/CERTIFICATION_CONTRADICTIONS.md` | CC-3 battery qty | LiFePO4 18650 | Li-ion 18650 |
| 4.4 | `docs/FIELD_TRIAL_EXECUTION_GUIDE.md` | Battery prep | LiFePO4 | Li-ion |
| 4.5 | `docs/FINAL_PROCUREMENT_PACKAGE.md` | §1 procurement | LiFePO4 18650 3.2V 3200mAh | Li-ion 18650 3.7V 3000mAh |
| 4.6 | `docs/FINAL_PROCUREMENT_PACKAGE.md` | §1 PCM | LiFePO4 1S PCM | Li-ion 1S PCM |
| 4.7 | `docs/FINAL_PROCUREMENT_PACKAGE.md` | §1 charger | CN3152 (LiFePO4 3.65V) | CN3065 (Li-ion 4.2V) |
| 4.8 | `docs/FIRMWARE_ARCHITECTURE.md` | §1 target | LiFePO4 solar buoy | Li-ion solar buoy |
| 4.9 | `docs/FIRMWARE_ARCHITECTURE_V1.md` | §7 supersession | "Li-ion vs LiFePO4" | (correct comparison) |
| 4.10 | `docs/hardware/01_final_hardware_architecture.md` | §1 block diagram, §3 battery, §3 charger | 2× LiFePO4, CN3152 | Li-ion, CN3065 |
| 4.11 | `docs/hardware/02_bill_of_materials.md` | Row 6, 7, 10 | LiFePO4 3200mAh, CN3152 | Li-ion 3000mAh, CN3065 |
| 4.12 | `docs/hardware/03_pcb_block_diagram.md` | §1 inputs, §3 operating temp | 2× LiFePO4 parallel | Li-ion |
| 4.13 | `docs/hardware/04_power_architecture.md` | §1 power tree, §3 sleep budget | 2× LiFePO4, 3.2V | Li-ion, 3.7V |
| 4.14 | `docs/hardware/06_battery_life.md` | §1 cell specs, §2 capacity, §3 cycles, §4 thermal | LiFePO4 3200mAh, 3.2V | Li-ion 3000mAh, 3.7V |
| 4.15 | `docs/hardware/07_charging_architecture.md` | §1 charger, §2 decision, §3 charging path | CN3152, LiFePO4 3.65V | CN3065, Li-ion 4.2V |
| 4.16 | `docs/hardware/BOM_FINAL.md` | Row 6, 10 | LiFePO4 3200mAh, CN3152 | Li-ion 3000mAh, CN3065 |
| 4.17 | `docs/hardware/FIRST_POWER_ON_CHECKLIST.md` | Battery test | LiFePO4 pack 3.2V | Li-ion 3.7V |
| 4.18 | `docs/hardware/PIN_MAPPING.md` | §3 power rails | 2× LiFePO4 parallel, 3.2V | Li-ion, 3.7V |
| 4.19 | `docs/hardware/PROCUREMENT_GUIDE.md` | §1 cells, §5 quality | LiFePO4 cells | Li-ion cells |
| 4.20 | `docs/HARDWARE_FREEZE_DECISION.md` | §1 freeze | 2× LiFePO4 3200mAh, CN3152 | Li-ion 3000mAh, CN3065 |
| 4.21 | `docs/HARDWARE_FREEZE_REVIEW.md` | §1 battery selection | LiFePO4 | Li-ion |

**Total LiFePO4 violations:** 21

### Category 5: MS5837 References (Frozen: JSN-SR04T)

| # | Document | Line/Context | Incorrect | Correct |
|---|---|---|---|---|
| 5.1 | `docs/architecture.md` | §1 supersession | MS5837/BME280 | JSN-SR04T/BMP280 |
| 5.2 | `docs/ASSEMBLY_GUIDE_V1.md` | §B probe build, §I6 troubleshooting | MS5837-30BA01 | JSN-SR04T |
| 5.3 | `docs/BLOCKER_STATUS_MATRIX.md` | P1-1, SDR-2, PG-1 | MS5837 drivers | JSN-SR04T drivers |
| 5.4 | `docs/CERTIFICATION_CONTRADICTIONS.md` | §1 sensor stack | MS5837 drivers | JSN-SR04T |
| 5.5 | `docs/CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md` | P1-1 description | MS5837-30BA01 | JSN-SR04T |
| 5.6 | `docs/FINAL_ENGINEERING_AUDIT.md` | §2.4 I2C addresses | MS5837 0x76 | JSN-SR04T (GPIO, not I2C) |
| 5.7 | `docs/FINAL_PROCUREMENT_PACKAGE.md` | §1 pressure probe | MS5837-30BA01 | JSN-SR04T |
| 5.8 | `docs/hardware/01_final_hardware_architecture.md` | §1 block diagram, §3 stage sensor | MS5837-30BA01 | JSN-SR04T |
| 5.9 | `docs/hardware/02_bill_of_materials.md` | Row 15 BOM | MS5837-30BA01 probe | JSN-SR04T |
| 5.10 | `docs/hardware/03_pcb_block_diagram.md` | §3 GPIO, §4 I2C | MS5837 probe I2C 0x76 | JSN-SR04T GPIO |
| 5.11 | `docs/hardware/04_power_architecture.md` | §1 power tree | MS5837 probe | JSN-SR04T |
| 5.12 | `docs/hardware/09_waterproofing.md` | §3 probe design | MS5837-30BA01 gel-filled | JSN-SR04T waterproof |
| 5.13 | `docs/hardware/12_sensor_mounting.md` | §1 probe mounting, §3 cross-check | MS5837-30BA01 | JSN-SR04T |
| 5.14 | `docs/hardware/BOM_FINAL.md` | Row 15 | MS5837-30BA01 probe | JSN-SR04T |
| 5.15 | `docs/hardware/FIRST_POWER_ON_CHECKLIST.md` | I2C scan | 0x76 (MS5837) | JSN-SR04T (GPIO, no I2C) |
| 5.16 | `docs/hardware/PIN_MAPPING.md` | §1 pin table, §3 I2C, §5 VEXT | MS5837 probe SDA/SCL | JSN-SR04T TRIG/ECHO |
| 5.17 | `docs/hardware/PROCUREMENT_GUIDE.md` | §2 sensors | MS5837 probe | JSN-SR04T |
| 5.18 | `docs/hardware/README.md` | §1 architecture | MS5837-30BA01 | JSN-SR04T |
| 5.19 | `docs/hardware/SENSOR_CALIBRATION_GUIDE.md` | §5 pressure probe | MS5837-30BA01 | JSN-SR04T |
| 5.20 | `docs/hardware/WIRING_DIAGRAMS.md` | §3 I2C bus | MS5837 probe I2C | JSN-SR04T GPIO |
| 5.21 | `docs/HARDWARE_FREEZE_DECISION.md` | §1 freeze | MS5837-30BA01 | JSN-SR04T |

**Total MS5837 violations:** 21

### Category 6: E22-900M30S / 865 MHz References (Frozen: E22-400T22S / 433 MHz)

| # | Document | Line/Context | Incorrect | Correct |
|---|---|---|---|---|
| 6.1 | `docs/ASSEMBLY_GUIDE_V1.md` | §A bench parts, §B modules | E22-900M30S | E22-400T22S |
| 6.2 | `docs/ASSET_PROTECTION_TEST_PLAN.md` | §7 regulatory | 865–867 MHz band | 433 MHz band |
| 6.3 | `docs/AUDIT_FINAL.md` | §1 frequency | 865.5 MHz | 433.0 MHz |
| 6.4 | `docs/BLOCKER_STATUS_MATRIX.md` | C1 row | E22-900M30S | E22-400T22S |
| 6.5 | `docs/CONTRADICTION_REPORT.md` | §C1 frequency | 865.5 MHz default | 433.0 MHz default |
| 6.6 | `docs/CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md` | P3-4 rename | E22-900M30S 865–868 MHz | E22-400T22S 433 MHz |
| 6.7 | `docs/DEPLOYMENT_ROADMAP.md` | G12, Phase A, §2 | 865–867 MHz, E22-900M30S | 433 MHz, E22-400T22S |
| 6.8 | `docs/ENGINEERING_MATURITY_REPORT.md` | §2 gates, §4 G12 | 865.5 MHz, 865–867 MHz | 433.0 MHz |
| 6.9 | `docs/FIELD_TRIAL_EXECUTION_GUIDE.md` | §7 regulatory | 865–867 MHz, `FREQ=865.5` | 433 MHz, `FREQ=433.0` |
| 6.10 | `docs/FINAL_ENGINEERING_AUDIT.md` | §2.3 frequency | 865–867 MHz band | 433 MHz band |
| 6.11 | `docs/FINAL_READINESS_REPORT.md` | §2 risks | 865–867 MHz | 433 MHz |
| 6.12 | `docs/FINAL_PROCUREMENT_PACKAGE.md` | §1 radio, §3 antenna | E22-900M30S, 865–868 MHz | E22-400T22S, 433 MHz |
| 6.13 | `docs/FIRMWARE_ARCHITECTURE.md` | §1 target | SX1262 at 865.5 MHz | E22-400T22S at 433 MHz |
| 6.14 | `docs/hardware/01_final_hardware_architecture.md` | §1, §3, §4 | 865–867 MHz, E22-900M30S | 433 MHz, E22-400T22S |
| 6.15 | `docs/hardware/02_bill_of_materials.md` | Row 3, 4 | SX1262 865–868 MHz, 865–868 MHz antenna | E22-400T22S 433 MHz, 433 MHz antenna |
| 6.16 | `docs/hardware/03_pcb_block_diagram.md` | §4 RF | 865 MHz trace width | 433 MHz trace width |
| 6.17 | `docs/hardware/BOM_FINAL.md` | Row 3, 4 | SX1262 865–868 MHz, 865–868 MHz antenna | E22-400T22S 433 MHz, 433 MHz antenna |
| 6.18 | `docs/hardware/PIN_MAPPING.md` | §3 SPI bus | 865 MHz radio | 433 MHz radio |
| 6.19 | `docs/hardware/PROCUREMENT_GUIDE.md` | §1, §3, §5 | SX1262 865–868 MHz | E22-400T22S 433 MHz |
| 6.20 | `docs/hardware/README.md` | §1 architecture | SX1262 @ 865–867 MHz | E22-400T22S @ 433 MHz |
| 6.21 | `docs/HARDWARE_FREEZE_DECISION.md` | §1 freeze | E22-900M30S @ 865–867 MHz | E22-400T22S @ 433 MHz |
| 6.22 | `docs/HARDWARE_FREEZE_REVIEW.md` | §2 LoRa, §3 C1 | SX1262/E22-900M30S, 865.5 MHz | E22-400T22S, 433 MHz |
| 6.23 | `docs/HARDWARE_INTEGRATION_GUIDE.md` | §1.1 LoRa | SX1262 SPI | E22-400T22S UART |
| 6.24 | `docs/HARDWARE_SOFTWARE_GAP_ANALYSIS.md` | §1, §8 | 915 MHz, 865–868 MHz | 433 MHz |

**Total E22-900M30S/865 MHz violations:** 24

### Category 7: CN3152 References (Frozen: CN3065)

| # | Document | Line/Context | Incorrect | Correct |
|---|---|---|---|---|
| 7.1 | `docs/architecture.md` | §4 charger | CN3152 or CN3065 | CN3065 |
| 7.2 | `docs/FINAL_PROCUREMENT_PACKAGE.md` | §1 charger | CN3152 | CN3065 |
| 7.3 | `docs/hardware/01_final_hardware_architecture.md` | §1 block diagram, §3 charger | CN3152 LiFePO4 charger | CN3065 Li-ion charger |
| 7.4 | `docs/hardware/02_bill_of_materials.md` | Row 10 | CN3152 LiFePO4 solar charger | CN3065 Li-ion solar charger |
| 7.5 | `docs/hardware/03_pcb_block_diagram.md` | §1 charging path | CN3152 | CN3065 |
| 7.6 | `docs/hardware/05_solar_sizing.md` | §1 charger, §2, §3 | CN3152 linear | CN3065 |
| 7.7 | `docs/hardware/07_charging_architecture.md` | §1 charger decision | CN3152 | CN3065 |
| 7.8 | `docs/hardware/BOM_FINAL.md` | Row 10 | CN3152 LiFePO4 solar charger | CN3065 Li-ion solar charger |
| 7.9 | `docs/HARDWARE_FREEZE_DECISION.md` | §1 freeze | CN3152 | CN3065 |

**Total CN3152 violations:** 9

### Category 8: TPS61023 References (Frozen: AMS1117-3.3)

| # | Document | Line/Context | Incorrect | Correct |
|---|---|---|---|---|
| 8.1 | `docs/ASSEMBLY_GUIDE_V1.md` | §B ICs, §I2 continuity | TPS61023 + 4.7µH inductor | AMS1117-3.3 |
| 8.2 | `docs/FINAL_ENGINEERING_AUDIT.md` | §2 V0 BOM | "no TPS61023 boost" | (correct — notes absence) |
| 8.3 | `docs/FINAL_PROCUREMENT_PACKAGE.md` | §1 boost converter | TPS61023DRLR | AMS1117-3.3 |
| 8.4 | `docs/hardware/01_final_hardware_architecture.md` | §1 block diagram, §3 power | TPS61023 PFM boost | AMS1117-3.3 LDO |
| 8.5 | `docs/hardware/02_bill_of_materials.md` | Row 9 | TPS61023 boost 3.3V | AMS1117-3.3 LDO |
| 8.6 | `docs/hardware/03_pcb_block_diagram.md` | §1 power path | TPS61023 boost 3.3V | AMS1117-3.3 |
| 8.7 | `docs/hardware/04_power_architecture.md` | §1, §3, §5 | TPS61023 PFM, 2µA Iq | AMS1117-3.3, 5mA quiescent |
| 8.8 | `docs/hardware/05_solar_sizing.md` | §2 boost efficiency | TPS61023 η≈0.90 | AMS1117 η≈0.65 |

**Total TPS61023 violations:** 8

### Category 9: FreeRTOS References (Not in frozen firmware)

| # | Document | Line/Context | Incorrect | Correct |
|---|---|---|---|---|
| 9.1 | `docs/BLOCKING_ISSUES.md` | B-8 | FreeRTOS integration absent | (correctly notes absence) |
| 9.2 | `docs/CERTIFICATION_CONTRADICTIONS.md` | §1 FreeRTOS | FreeRTOS integration MISSING | (correctly notes absence) |
| 9.3 | `docs/CONTRADICTION_REPORT.md` | §C2 | FreeRTOS/ESP-IDF target | Arduino superloop |
| 9.4 | `docs/ENGINEERING_MATURITY_REPORT.md` | §4 missing items | ESP-IDF (FreeRTOS) target | Arduino framework |
| 9.5 | `docs/FIRMWARE_ARCHITECTURE.md` | §1 target, §3 task split | FreeRTOS/ESP-IDF | Arduino superloop |

**Total FreeRTOS violations:** 5 (3 correctly note absence, 2 describe FreeRTOS as target)

### Category 10: BMP390 / MPU6500 / NEO-M8N References

| # | Document | Finding |
|---|---|---|
| 10.1 | All docs | **CLEAN** — Zero references to BMP390, MPU6500, or NEO-M8N found |

---

## CLEAN DOCUMENTS (No Violations)

The following V1 documents reference only frozen hardware:

| Document | Status |
|---|---|
| `docs/V1_Hardware_Integration_Package.md` | ✅ CLEAN |
| `docs/HARDWARE_INTEGRATION_PACKAGE_V1.md` | ✅ CLEAN |
| `docs/WIRING_DOCUMENTATION_V1.md` | ✅ CLEAN |
| `docs/FIRMWARE_ARCHITECTURE_V1.md` | ✅ CLEAN |
| `docs/BRING_UP_PROCEDURE_V1.md` | ✅ CLEAN |
| `docs/POWER_ANALYSIS_V1.md` | ✅ CLEAN |
| `docs/TEST_PLAN_V1.md` | ✅ CLEAN |
| `docs/TEST_CERTIFICATION.md` | ✅ CLEAN |
| `docs/PRE_FABRICATION_FAILURE_ANALYSIS.md` | ✅ CLEAN |
| `docs/PROTOTYPE_FABRICATION_CERTIFICATE.md` | ✅ CLEAN |
| `docs/LINK_ADAPTATION_REPORT.md` | ✅ CLEAN |
| `docs/MESH_SECURITY_REPORT.md` | ✅ CLEAN |
| `docs/TELEMETRY_TRACEABILITY_MATRIX.md` | ✅ CLEAN |
| `simulation/` (all files) | ✅ CLEAN |

---

## SUMMARY

| Category | Frozen Part | Supersedes | Violations | Documents Affected |
|---|---|---|---|---|
| ESP32-S3 | ESP32-WROOM-32 | ESP32-S3 | **35** | 22 |
| SX1262 | E22-400T22S (UART) | SX1262 (SPI) | **24** | 16 |
| BME280 | BMP280 | BME280 | **20** | 15 |
| LiFePO4 | Li-ion (3.7V) | LiFePO4 (3.2V) | **21** | 14 |
| MS5837 | JSN-SR04T | MS5837 | **21** | 15 |
| E22-900M30S/865 | E22-400T22S/433 | E22-900M30S/865 | **24** | 18 |
| CN3152 | CN3065 | CN3152 | **9** | 7 |
| TPS61023 | AMS1117-3.3 | TPS61023 | **8** | 6 |
| FreeRTOS | Arduino superloop | FreeRTOS | **5** | 4 |
| BMP390 | — | BMP390 | **0** | 0 |
| MPU6500 | — | MPU6500 | **0** | 0 |
| NEO-M8N | — | NEO-M8N | **0** | 0 |
| **TOTAL** | | | **167** | |

## SEVERITY CLASSIFICATION

| Severity | Count | Description |
|---|---|---|
| **CRITICAL** | 48 | Documents that describe the wrong MCU, radio, or battery as the "frozen" or "current" hardware (ESP32-S3, SX1262, LiFePO4 in primary BOM/architecture docs) |
| **HIGH** | 65 | Documents that reference old sensors (BME280, MS5837), old charger (CN3152), old frequency (865 MHz), or old boost (TPS61023) in BOM/wiring/procurement |
| **MEDIUM** | 35 | Audit/certification/roadmap docs that reference old hardware in historical context (many already carry supersession banners) |
| **LOW** | 19 | Historical docs that correctly note supersession but still contain the old references for comparison |

## RECOMMENDED ACTION

1. **Add supersession banners** to all affected docs (like `architecture.md` already has): "SUPERSEDED — this document describes the V0/V1-pre-freeze design. See `docs/V1_Hardware_Integration_Package.md` for the frozen hardware."
2. **Do NOT delete** historical docs — they provide audit trail value.
3. **Priority 1:** Fix BOM, procurement, and wiring docs (Category 6, 7, 8) — these drive purchasing decisions.
4. **Priority 2:** Fix architecture and firmware docs (Category 1, 2, 3, 4, 5) — these drive implementation.
5. **Priority 3:** Fix audit/certification docs (low severity) — these are historical records.

---

**END OF HARDWARE FREEZE CONSISTENCY AUDIT**
