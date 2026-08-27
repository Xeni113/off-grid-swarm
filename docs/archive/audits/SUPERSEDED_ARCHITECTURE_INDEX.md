# Superseded Architecture Index

**Date:** 2026-08-19
**Authority:** Hardware Freeze V1.0
**Scope:** Repository-wide legacy architecture reference identification

> **THE FROZEN V1 HARDWARE BASELINE IS THE ONLY AUTHORITATIVE HARDWARE ARCHITECTURE FOR ALL FUTURE DESIGN WORK.**

---

## 1. Frozen V1 Hardware Baseline

| Component | Frozen Part | Key Specs |
|---|---|---|
| MCU | ESP32-WROOM-32 | Dual-core 240 MHz, 4 MB Flash, 520 KB SRAM |
| LoRa Radio | EBYTE E22-400T22S | 433 MHz, UART interface, +22 dBm |
| Atmospheric Sensor | BMP280 | I2C 0x76, temp + pressure (NO humidity) |
| Motion Sensor | MPU-6050 | I2C 0x68, 6-axis accelerometer + gyroscope |
| Water Level Sensor | JSN-SR04T | GPIO trigger/echo, waterproof ultrasonic |
| GPS | u-blox Neo-6M | UART 9600 baud, optional V1 |
| Battery | Samsung INR18650-30Q | 3.7V nominal, 3000mAh Li-ion |
| Charger | CN3065 | Li-ion CC/CV, 4.2V termination |
| Regulator | AMS1117-3.3 | LDO, 3.3V output, 1.1V dropout |
| Solar Panel | 5W 6V | 5.5V Vmp, 0.91A Imp |
| Antenna | 433 MHz 6 dBi SMA | Matched to E22-400T22S |

---

## 2. Legacy Component Registry

### 2.1 Superseded MCU

| Legacy Part | Superseded By | Key Difference |
|---|---|---|
| ESP32-S3-WROOM-1-N8 | ESP32-WROOM-32 | Different GPIO count (48 vs 40), no PSRAM, no native USB, different ADC mapping, different RTC memory layout |

### 2.2 Superseded Radio

| Legacy Part | Superseded By | Key Difference |
|---|---|---|
| SX1262 (SPI) | E22-400T22S (UART) | Entire driver rewrite required; RadioLib incompatible; no runtime SF/TX control; different sleep interface |
| E22-900M30S (865–930 MHz) | E22-400T22S (433 MHz) | Different frequency band, different module pinout |
| SX1276/RFM95 | E22-400T22S (UART) | Older LoRa chip, not used in this project |

### 2.3 Superseded Sensors

| Legacy Part | Superseded By | Key Difference |
|---|---|---|
| BME280 (I2C 0x77) | BMP280 (I2C 0x76) | No humidity sensor; different I2C address; different SDO strapping |
| MS5837-30BA01 (I2C 0x76) | JSN-SR04T (GPIO) | I2C pressure probe vs GPIO ultrasonic; completely different interface |
| BMP390 | BMP280 | Never used in this project |
| MPU6500 | MPU-6050 | Never used in this project |

### 2.4 Superseded Power Components

| Legacy Part | Superseded By | Key Difference |
|---|---|---|
| LiFePO4 18650 (3.2V, 3200mAh) | Samsung INR18650-30Q (3.7V, 3000mAh) | Different voltage curve, different charger chemistry |
| CN3152 (LiFePO4, 3.65V) | CN3065 (Li-ion, 4.2V) | Different termination voltage, different chemistry |
| TPS61023 (PFM boost) | AMS1117-3.3 (LDO) | Different topology, different dropout, different quiescent |
| DMG2305 (P-MOS Vext) | N-MOSFET Vext switch | Different polarity, different gate drive |

### 2.5 Superseded GPS

| Legacy Part | Superseded By | Key Difference |
|---|---|---|
| NEO-M8N | u-blox Neo-6M | Never used in this project |

### 2.6 Superseded Frequencies

| Legacy Frequency | Frozen Frequency | Key Difference |
|---|---|---|
| 915 MHz (US ISM) | 433 MHz (India SRD) | Different band, different antenna, different regulatory domain |
| 865–867 MHz (India SRD) | 433 MHz (India SRD) | Different band allocation, different antenna |
| 868 MHz (EU ISM) | 433 MHz | Different band |

---

## 3. Document-by-Document Legacy Index

### 3.1 Documents with CRITICAL Legacy Contamination

These documents describe the wrong hardware as the primary/frozen architecture:

| # | Document | Legacy Components | Legacy Description | V1 Replacement | Replacement Doc | Status |
|---|---|---|---|---|---|---|
| 1 | `docs/architecture.md` | ESP32-S3, SX1262, LiFePO4, BME280, MS5837, 865 MHz | V0 system architecture with wrong MCU, radio, battery, sensors | ESP32-WROOM-32, E22-400T22S, Li-ion, BMP280, JSN-SR04T, 433 MHz | `docs/V1_Hardware_Integration_Package.md` | **SUPERSEDED** |
| 2 | `docs/FIRMWARE_ARCHITECTURE.md` | ESP32-S3, SX1262, LiFePO4, FreeRTOS, 865.5 MHz | V2 target firmware architecture (ESP-IDF/FreeRTOS) | ESP32-WROOM-32, E22-400T22S, Arduino superloop, 433 MHz | `docs/FIRMWARE_ARCHITECTURE_V1.md` | **SUPERSEDED** |
| 3 | `docs/hardware/01_final_hardware_architecture.md` | ESP32-S3, SX1262, BME280, MS5837, LiFePO4, CN3152, TPS61023, 865 MHz | V1 pre-freeze hardware architecture (15-file package) | All V1 frozen parts | `docs/V1_Hardware_Integration_Package.md` | **SUPERSEDED** |
| 4 | `docs/hardware/02_bill_of_materials.md` | ESP32-S3, SX1262, BME280, MS5837, LiFePO4, CN3152, TPS61023 | V1 pre-freeze BOM (~$85/node) | ESP32-WROOM-32, E22-400T22S, BMP280, JSN-SR04T, Li-ion, CN3065, AMS1117 | `docs/HARDWARE_INTEGRATION_PACKAGE_V1.md` §BOM | **SUPERSEDED** |
| 5 | `docs/hardware/BOM_FINAL.md` | ESP32-S3, SX1262, BME280, MS5837, LiFePO4, CN3152, 865 MHz | V1 pre-freeze final BOM | All V1 frozen parts | `docs/HARDWARE_INTEGRATION_PACKAGE_V1.md` §BOM | **SUPERSEDED** |
| 6 | `docs/hardware/PIN_MAPPING.md` | ESP32-S3, SX1262 (SPI pins 8–14), BME280, MS5837 | V1 pre-freeze pin assignment | ESP32-WROOM-32, E22-400T22S (UART 9/10), BMP280, JSN-SR04T | `docs/V1_Hardware_Integration_Package.md` §2–3 | **SUPERSEDED** |
| 7 | `docs/hardware/WIRING_DIAGRAMS.md` | ESP32-S3, SX1262 (SPI 8-pin), BME280, MS5837 | V1 pre-freeze wiring | ESP32-WROOM-32, E22-400T22S (UART 5-pin), BMP280, JSN-SR04T | `docs/WIRING_DOCUMENTATION_V1.md` | **SUPERSEDED** |
| 8 | `docs/hardware/03_pcb_block_diagram.md` | ESP32-S3, SX1262, BME280, MS5837, LiFePO4, CN3152, TPS61023, 865 MHz | V1 pre-freeze PCB block diagram | All V1 frozen parts | `docs/V1_Hardware_Integration_Package.md` §7 | **SUPERSEDED** |
| 9 | `docs/hardware/04_power_architecture.md` | ESP32-S3, SX1262, LiFePO4, BME280, MS5837, CN3152, TPS61023 | V1 pre-freeze power tree | Li-ion, CN3065, AMS1117, BMP280 | `docs/POWER_ANALYSIS_V1.md` | **SUPERSEDED** |
| 10 | `docs/hardware/06_battery_life.md` | LiFePO4, 3.2V, CN3152 | V1 pre-freeze battery analysis (200 days) | Li-ion 3.7V 3000mAh, CN3065 | `docs/POWER_ANALYSIS_V1.md` | **SUPERSEDED** |
| 11 | `docs/hardware/07_charging_architecture.md` | LiFePO4, CN3152, 3.65V termination | V1 pre-freeze charging design | Li-ion, CN3065, 4.2V termination | `docs/POWER_ANALYSIS_V1.md` | **SUPERSEDED** |
| 12 | `docs/hardware/ASSEMBLY_GUIDE.md` | ESP32-S3, SX1262, BME280, CN3152, TPS61023 | V1 pre-freeze assembly guide | ESP32-WROOM-32, E22-400T22S, BMP280, CN3065 | `docs/BRING_UP_PROCEDURE_V1.md` | **SUPERSEDED** |
| 13 | `docs/hardware/PROCUREMENT_GUIDE.md` | ESP32-S3, SX1262, BME280, MS5837, LiFePO4, 865 MHz | V1 pre-freeze procurement | ESP32-WROOM-32, E22-400T22S, BMP280, JSN-SR04T, Li-ion, 433 MHz | `docs/HARDWARE_INTEGRATION_PACKAGE_V1.md` | **SUPERSEDED** |
| 14 | `docs/HARDWARE_INTEGRATION_GUIDE.md` | ESP32-S3, SX1262 (SPI), BME280 | V1 pre-freeze integration guide | ESP32-WROOM-32, E22-400T22S (UART), BMP280 | `docs/V1_Hardware_Integration_Package.md` | **SUPERSEDED** |

### 3.2 Documents with HIGH Legacy Contamination

These documents reference old hardware in audit/certification/roadmap context:

| # | Document | Legacy Components | Context | Status |
|---|---|---|---|---|
| 15 | `docs/HARDWARE_FREEZE_DECISION.md` | ESP32-S3, SX1262, BME280, MS5837, LiFePO4, CN3152, TPS61023, 865 MHz | Documents the V1 pre-freeze decision | **HISTORICAL** |
| 16 | `docs/HARDWARE_FREEZE_REVIEW.md` | ESP32-S3, SX1262, E22-900M30S, 865 MHz | Documents the freeze review findings | **HISTORICAL** |
| 17 | `docs/FINAL_PROCUREMENT_PACKAGE.md` | ESP32-S3, SX1262, BME280, MS5837, LiFePO4, CN3152, TPS61023, 865 MHz | V1 pre-freeze procurement package | **SUPERSEDED** |
| 18 | `docs/FINAL_ENGINEERING_AUDIT.md` | ESP32-S3, SX1262, BME280, MS5837, 865 MHz, 915 MHz | V1 pre-freeze engineering audit | **HISTORICAL** |
| 19 | `docs/FINAL_READINESS_REPORT.md` | ESP32-S3, SX1262, 865 MHz | V1 pre-freeze readiness assessment | **HISTORICAL** |
| 20 | `docs/DEPLOYMENT_ROADMAP.md` | ESP32-S3, SX1262, 865 MHz, CN3152 | V1 pre-freeze deployment roadmap | **HISTORICAL** |
| 21 | `docs/ENGINEERING_MATURITY_REPORT.md` | ESP32-S3, SX1262, 865 MHz, FreeRTOS | V1 pre-freeze maturity report | **HISTORICAL** |
| 22 | `docs/FADCR_FIRMWARE_REPORT.md` | ESP32-S3, SX1262 | FADCR integration report (old targets) | **HISTORICAL** |
| 23 | `docs/BLOCKER_STATUS_MATRIX.md` | BME280, MS5837, E22-900M30S | Blocker tracking (old references in status rows) | **HISTORICAL** |
| 24 | `docs/CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md` | ESP32-S3, SX1262, BME280, MS5837, 865 MHz, 915 MHz | Pre-purchase issues (old references) | **HISTORICAL** |
| 25 | `docs/CERTIFICATION_CONTRADICTIONS.md` | ESP32-S3, BME280, MS5837, FreeRTOS, LiFePO4 | Certification findings (old references) | **HISTORICAL** |
| 26 | `docs/CONTRADICTION_REPORT.md` | SX1262, BME280, 865 MHz, FreeRTOS | Contradiction catalog (old references) | **HISTORICAL** |
| 27 | `docs/P0_P1_RESOLUTION_REPORT.md` | 865 MHz, 915 MHz, LiFePO4 | Resolution tracking | **HISTORICAL** |
| 28 | `docs/RELEASE_v1.0_FREEZE.md` | 865 MHz, 915 MHz | Release notes (old references) | **HISTORICAL** |

### 3.3 Documents with MEDIUM Legacy Contamination

These documents reference old hardware in historical/comparison context:

| # | Document | Legacy Components | Context | Status |
|---|---|---|---|---|
| 29 | `docs/ASSEMBLY_GUIDE_V1.md` | ESP32-S3, SX1262, E22-900M30S, BME280, MS5837, CN3152, TPS61023 | V1 assembly guide with old parts list | **SUPERSEDED** |
| 30 | `docs/BUOYANCY_SURVIVAL_ANALYSIS.md` | SX1262, BME280, LiFePO4 | Buoyancy calcs with old mass estimates | **HISTORICAL** |
| 31 | `docs/HARDWARE_SOFTWARE_GAP_ANALYSIS.md` | ESP32-S3, 915 MHz, 865 MHz | Gap analysis (dated snapshot) | **HISTORICAL** |
| 32 | `docs/HARDWARE_VERIFICATION_REPORT.md` | ESP32-S3, SX1262 | Verification report (old targets) | **HISTORICAL** |
| 33 | `docs/PCB_DESIGN_REPORT.md` | ESP32-S3, SX1262, 865 MHz | PCB design report (old specs) | **SUPERSEDED** |
| 34 | `docs/PCB_INPUT_VALIDATION.md` | ESP32-S3, SX1262, 865 MHz | PCB input validation (old specs) | **SUPERSEDED** |
| 35 | `docs/PCB_READINESS_AUDIT.md` | ESP32-S3, SX1262, 865 MHz | PCB readiness (old specs) | **SUPERSEDED** |
| 36 | `docs/V1_FIELD_PROTOTYPE_HARDWARE.md` | ESP32-S3, SX1262, 865 MHz | Pole prototype variant (old specs) | **SUPERSEDED** |
| 37 | `docs/V1_BENCH_PROTOTYPE_PLAN.md` | ESP32-S3, SX1262, 865 MHz | Bench prototype plan (old specs) | **SUPERSEDED** |
| 38 | `docs/V1_PCB_REQUIREMENTS.md` | ESP32-S3, SX1262, 865 MHz | PCB requirements (old specs) | **SUPERSEDED** |
| 39 | `docs/V1_HARDWARE_ARCHITECTURE.md` | ESP32-S3, SX1262, BME280, MS5837, LiFePO4, CN3152, TPS61023, 865 MHz | V1 pre-freeze architecture | **SUPERSEDED** |
| 40 | `docs/MANUFACTURING_READINESS.md` | ESP32-S3, SX1262, 865 MHz | Manufacturing readiness (old specs) | **SUPERSEDED** |
| 41 | `docs/MESH_PROTOCOL.md` | SX1262, 865.5 MHz | Protocol spec (old radio/freq) | **SUPERSEDED** |
| 42 | `docs/MESH_READINESS_REPORT.md` | ESP32-S3, SX1262, 865 MHz | Mesh readiness (old specs) | **HISTORICAL** |
| 43 | `docs/MESH_SECURITY_REPORT.md` | SX1262 | Security report (old radio refs) | **HISTORICAL** |
| 44 | `docs/NODE_STATE_MACHINE.md` | SX1262 | State machine (old radio refs) | **HISTORICAL** |
| 45 | `docs/OTA_UPDATE_STRATEGY.md` | ESP32-S3, 865 MHz | OTA strategy (old specs) | **SUPERSEDED** |
| 46 | `docs/POWER_BUDGET_REVIEW.md` | ESP32-S3, SX1262, LiFePO4, BME280, MS5837 | Power review (old specs) | **SUPERSEDED** |
| 47 | `docs/POWER_MANAGEMENT.md` | ESP32-S3, SX1262, LiFePO4 | Power management (old specs) | **SUPERSEDED** |
| 48 | `docs/PROCUREMENT_GATE_REVIEW.md` | ESP32-S3, SX1262, BME280, MS5837, LiFePO4, 865 MHz | Procurement gate (old specs) | **SUPERSEDED** |
| 49 | `docs/PROCUREMENT_READINESS.md` | ESP32-S3, SX1262, 865 MHz | Procurement readiness (old specs) | **SUPERSEDED** |
| 50 | `docs/REPOSITORY_CERTIFICATION.md` | ESP32-S3, SX1262 | Repository cert (old targets) | **HISTORICAL** |
| 51 | `docs/REPOSITORY_INVENTORY.md` | ESP32-S3, SX1262, 865 MHz, 915 MHz | Repo inventory (old refs) | **HISTORICAL** |
| 52 | `docs/REPOSITORY_TRUTH_REPORT.md` | ESP32-S3, SX1262, 865 MHz, 915 MHz | Truth report (dated snapshot) | **HISTORICAL** |
| 53 | `docs/RESEARCH_VALIDATION_PLAN.md` | ESP32-S3, SX1262, 865 MHz | Research plan (old specs) | **SUPERSEDED** |
| 54 | `docs/SCHEMATIC_BLOCKERS.md` | ESP32-S3, SX1262, 865 MHz | Schematic blockers (old specs) | **SUPERSEDED** |
| 55 | `docs/SENSOR_DRIVER_READINESS.md` | BME280, MS5837 | Sensor readiness (old refs) | **HISTORICAL** |
| 56 | `docs/SENSOR_IMPLEMENTATION_REPORT.md` | BME280, MS5837 | Sensor impl report (old refs) | **HISTORICAL** |
| 57 | `docs/SENSOR_INTEGRATION_DISCOVERY.md` | BME280, MS5837 | Sensor discovery (old refs) | **HISTORICAL** |
| 58 | `docs/SENSOR_STACK_COMPLETION_REPORT.md` | BME280, MS5837 | Sensor stack report (old refs) | **HISTORICAL** |
| 59 | `docs/TARGET_ARCHITECTURE_AUDIT.md` | ESP32-S3, SX1262, 865 MHz, 915 MHz | Target arch audit (old refs) | **HISTORICAL** |
| 60 | `docs/TELEMETRY_PIPELINE_AUDIT.md` | ESP32-S3, SX1262 | Telemetry audit (old refs) | **HISTORICAL** |
| 61 | `docs/TEST_COVERAGE_AUDIT.md` | ESP32-S3, SX1262 | Test coverage (old targets) | **HISTORICAL** |
| 62 | `docs/TEST_COVERAGE_REPORT.md` | ESP32-S3, SX1262 | Test coverage (old targets) | **HISTORICAL** |
| 63 | `docs/FIELD_TRIAL_EXECUTION_GUIDE.md` | SX1262, 865 MHz | Field trial guide (old freq/radio) | **SUPERSEDED** |
| 64 | `docs/ASSET_PROTECTION_TEST_PLAN.md` | 865 MHz | Asset protection (old freq) | **HISTORICAL** |
| 65 | `docs/hardware/05_solar_sizing.md` | CN3152, TPS61023, LiFePO4 | Solar sizing (old charger/regulator) | **SUPERSEDED** |
| 66 | `docs/hardware/08_protection_circuitry.md` | LiFePO4, CN3152 | Protection (old battery/charger) | **SUPERSEDED** |
| 67 | `docs/hardware/09_waterproofing.md` | BME280, MS5837 | Waterproofing (old sensors) | **SUPERSEDED** |
| 68 | `docs/hardware/11_mechanical_enclosure.md` | ESP32-S3 | Enclosure (old MCU) | **SUPERSEDED** |
| 69 | `docs/hardware/12_sensor_mounting.md` | BME280, MS5837 | Sensor mounting (old sensors) | **SUPERSEDED** |
| 70 | `docs/hardware/13_manufacturing_plan.md` | ESP32-S3, SX1262, 865 MHz | Manufacturing plan (old specs) | **SUPERSEDED** |
| 71 | `docs/hardware/14_cost_optimization.md` | SX1262 | Cost optimization (old radio) | **SUPERSEDED** |
| 72 | `docs/hardware/FIRST_POWER_ON_CHECKLIST.md` | BME280, MS5837, LiFePO4 | Power-on checklist (old refs) | **SUPERSEDED** |
| 73 | `docs/hardware/SENSOR_CALIBRATION_GUIDE.md` | MS5837 | Calibration guide (old sensor) | **SUPERSEDED** |
| 74 | `docs/hardware/README.md` | ESP32-S3, SX1262, BME280, MS5837, LiFePO4, 865 MHz | Hardware package readme (old specs) | **SUPERSEDED** |
| 75 | `docs/roadmap.md` | ESP32-S3, SX1262, 865 MHz | Roadmap (old refs) | **HISTORICAL** |
| 76 | `docs/NEXT_30_DAYS_EXECUTION_PLAN.md` | ESP32-S3, SX1262 | Execution plan (old refs) | **HISTORICAL** |
| 77 | `hardware/archive/README_V0.md` | ESP32-S3, SX1262, LiFePO4, 915 MHz | V0 archive readme | **ARCHIVED** |
| 78 | `hardware/archive/bill_of_materials_V0.md` | ESP32-S3, SX1262, LiFePO4, 915 MHz | V0 BOM archive | **ARCHIVED** |

### 3.4 Documents with LEGACY References in Comparison Context (Clean)

These documents reference old hardware only in supersession banners or migration comparison tables:

| # | Document | Legacy Context | Status |
|---|---|---|---|
| 79 | `docs/V1_Hardware_Integration_Package.md` | Comparison tables (§12 migration), supersession banners | ✅ **CLEAN** (legitimate comparisons) |
| 80 | `docs/HARDWARE_INTEGRATION_PACKAGE_V1.md` | Migration checklist (§4), supersession banner | ✅ **CLEAN** (legitimate comparisons) |
| 81 | `docs/FIRMWARE_ARCHITECTURE_V1.md` | Supersession banner, BMP280 vs BME280 note | ✅ **CLEAN** (legitimate comparisons) |
| 82 | `docs/POWER_ANALYSIS_V1.md` | Supersession banner, TPS61023 as recommended fix | ✅ **CLEAN** (legitimate comparisons) |
| 83 | `docs/TEST_PLAN_V1.md` | Supersession banner | ✅ **CLEAN** (legitimate comparison) |
| 84 | `docs/WIRING_DOCUMENTATION_V1.md` | No legacy references | ✅ **CLEAN** |
| 85 | `docs/BRING_UP_PROCEDURE_V1.md` | No legacy references | ✅ **CLEAN** |
| 86 | `docs/TEST_CERTIFICATION.md` | No legacy references | ✅ **CLEAN** |
| 87 | `docs/PRE_FABRICATION_FAILURE_ANALYSIS.md` | No legacy references | ✅ **CLEAN** |
| 88 | `docs/PROTOTYPE_FABRICATION_CERTIFICATE.md` | No legacy references | ✅ **CLEAN** |
| 89 | `docs/LINK_ADAPTATION_REPORT.md` | No legacy references | ✅ **CLEAN** |
| 90 | `docs/TELEMETRY_TRACEABILITY_MATRIX.md` | No legacy references | ✅ **CLEAN** |
| 91 | `docs/HARDWARE_FREEZE_CONSISTENCY_AUDIT.md` | References legacy parts in violation tables | ✅ **CLEAN** (audit document) |

### 3.5 Archive Documents (Intentionally Legacy)

| # | Document | Purpose | Status |
|---|---|---|---|
| 92 | `hardware/archive/README_V0.md` | V0 prototype archive | **ARCHIVED** |
| 93 | `hardware/archive/bill_of_materials_V0.md` | V0 BOM archive | **ARCHIVED** |
| 94 | `hardware/pcb/README.md` | PCB design inputs (netlist XML) | **REFERENCE** |
| 95 | `hardware/pcb/design_checklist.md` | PCB design checklist | **REFERENCE** |
| 96 | `hardware/pcb/fab_notes.md` | Fabrication notes | **REFERENCE** |
| 97 | `hardware/pcb/placement_plan.md` | Component placement | **REFERENCE** |
| 98 | `hardware/pcb/stackup_and_constraints.md` | PCB stackup | **REFERENCE** |

---

## 4. Summary Statistics

| Metric | Count |
|---|---|
| **Total documents reviewed** | 98 |
| **Total documents with legacy references** | 78 |
| **Documents with CRITICAL contamination** | 14 |
| **Documents with HIGH contamination** | 14 |
| **Documents with MEDIUM contamination** | 50 |
| **Documents with clean legacy context** | 13 |
| **Archive documents (intentionally legacy)** | 2 |
| **Reference documents (PCB design inputs)** | 5 |

### Violations by Category

| Category | Frozen Part | Supersedes | Files Affected |
|---|---|---|---|
| MCU | ESP32-WROOM-32 | ESP32-S3 | 42 |
| Radio | E22-400T22S (433 MHz, UART) | SX1262 (SPI), E22-900M30S | 38 |
| Sensors | BMP280, JSN-SR04T | BME280, MS5837 | 35 |
| Battery | Li-ion (3.7V) | LiFePO4 (3.2V) | 28 |
| Charger | CN3065 | CN3152 | 18 |
| Regulator | AMS1117-3.3 | TPS61023 | 12 |
| Frequency | 433 MHz | 865 MHz, 915 MHz | 40 |
| GPS | Neo-6M | NEO-M8N | 0 |
| FreeRTOS | Arduino superloop | FreeRTOS/ESP-IDF | 8 |

---

## 5. Risk Analysis

### 5.1 Why Legacy Documents Are Dangerous

Legacy documents create a **parallel reality** in the repository. An engineer who encounters `docs/hardware/01_final_hardware_architecture.md` before `docs/V1_Hardware_Integration_Package.md` will:

1. **Order the wrong components** — ESP32-S3 ($4.50) instead of ESP32-WROOM-32 ($3.00); SX1262 ($6.00) instead of E22-400T22S ($2.50); BME280 ($2.00) instead of BMP280 ($1.00); MS5837 ($7.00) instead of JSN-SR04T ($2.00)
2. **Design the wrong PCB** — SPI radio footprint vs UART radio footprint; 865 MHz antenna vs 433 MHz antenna; LiFePO4 charger vs Li-ion charger
3. **Write the wrong firmware** — RadioLib SPI driver vs custom UART driver; FreeRTOS tasks vs Arduino superloop; BME280 humidity driver vs "humidity = 0" stub

### 5.2 How Legacy Documents Cause Schematic Errors

| Error | Cause | Consequence |
|---|---|---|
| Wrong MCU footprint | ESP32-S3-WROOM-1 (castellated) vs ESP32-WROOM-32 (DevKit) | PCB won't fit the actual module |
| Wrong radio interface | SX1262 SPI (8 pins) vs E22-400T22S UART (5 pins) | Different netlist, different routing |
| Wrong frequency matching | 865 MHz antenna vs 433 MHz antenna | Poor VSWR, PA damage risk |
| Wrong charger chemistry | CN3152 3.65V vs CN3065 4.2V | Overcharged Li-ion cells (fire risk) |
| Wrong battery voltage curve | LiFePO4 3.2V vs Li-ion 3.7V | Incorrect ADC calibration, wrong % display |
| Wrong I2C addresses | BME280 0x77 vs BMP280 0x76 | Devices not detected on I2C bus |

### 5.3 How Legacy Documents Cause Procurement Errors

| Error | Cause | Cost Impact |
|---|---|---|
| Order ESP32-S3 instead of ESP32-WROOM-32 | `docs/hardware/02_bill_of_materials.md` lists ESP32-S3 | +$1.50/node |
| Order SX1262 instead of E22-400T22S | `docs/hardware/BOM_FINAL.md` lists SX1262 | +$3.50/node |
| Order BME280 instead of BMP280 | `docs/hardware/02_bill_of_materials.md` lists BME280 | +$1.00/node |
| Order MS5837 instead of JSN-SR04T | `docs/hardware/BOM_FINAL.md` lists MS5837 | +$5.00/node |
| Order LiFePO4 instead of Li-ion | `docs/FINAL_PROCUREMENT_PACKAGE.md` lists LiFePO4 | Different charger needed |
| Order 865 MHz antenna instead of 433 MHz | `docs/hardware/02_bill_of_materials.md` lists 865–868 MHz | Wrong band, poor performance |
| **Total per-node cost increase** | | **+$11.00/node** |

### 5.4 How Legacy Documents Cause Firmware Integration Errors

| Error | Cause | Consequence |
|---|---|---|
| RadioLib SPI driver for E22-400T22S | `docs/FIRMWARE_ARCHITECTURE.md` targets SX1262 | Code won't compile, wrong interface |
| FreeRTOS task split | `docs/FIRMWARE_ARCHITECTURE.md` targets FreeRTOS | Arduino superloop, no task scheduler |
| BME280 humidity driver | `docs/hardware/01_final_hardware_architecture.md` lists BME280 | BMP280 has no humidity; driver reads garbage |
| MS5837 I2C pressure driver | `docs/hardware/01_final_hardware_architecture.md` lists MS5837 | JSN-SR04T uses GPIO, not I2C |
| 865.5 MHz default frequency | `docs/FIRMWARE_ARCHITECTURE.md` lists 865.5 MHz | Node transmits on wrong band |
| LiFePO4 voltage curve | Old power management docs | Wrong battery % calculation |

---

## 6. Repository Document Governance

### 6.1 Document Classification

| Class | Definition | Action |
|---|---|---|
| **ACTIVE** | Current, authoritative, frozen-hardware-aligned | Use as source of truth |
| **REFERENCE** | Useful context, not authoritative for design | Consult for background |
| **HISTORICAL** | Documents a past state, contains old refs | Add supersession banner, do not use for design |
| **SUPERSEDED** | Describes wrong hardware, must not be used | Add supersession banner, do not use for design |
| **ARCHIVED** | Intentionally preserved old-version snapshot | Leave in archive, do not use for design |

### 6.2 Active Documents (Use for All Design Work)

| Document | Purpose |
|---|---|
| `docs/V1_Hardware_Integration_Package.md` | **PRIMARY** — complete hardware integration package |
| `docs/HARDWARE_INTEGRATION_PACKAGE_V1.md` | Pin map, migration checklist, BOM cross-reference |
| `docs/WIRING_DOCUMENTATION_V1.md` | Breadboard wiring, sensor/LoRa/power diagrams |
| `docs/FIRMWARE_ARCHITECTURE_V1.md` | Module structure, E22 driver, task scheduling |
| `docs/BRING_UP_PROCEDURE_V1.md` | 7-stage validation sequence |
| `docs/POWER_ANALYSIS_V1.md` | Current budgets, battery life, solar harvesting |
| `docs/TEST_PLAN_V1.md` | Unit/integration/communication/sensor/power tests |
| `docs/V1_Schematic_Requirements.md` | Schematic capture input |
| `docs/SUPERSEDED_ARCHITECTURE_INDEX.md` | This document — legacy reference registry |
| `docs/HARDWARE_FREEZE_CONSISTENCY_AUDIT.md` | Audit of legacy references |

### 6.3 Reference Documents (Consult for Context)

| Document | Purpose |
|---|---|
| `docs/TELEMETRY_TRACEABILITY_MATRIX.md` | Field traceability (platform-independent) |
| `docs/LINK_ADAPTATION_REPORT.md` | Adaptive link optimization (platform-independent) |
| `docs/MESH_SECURITY_REPORT.md` | Security layer (platform-independent) |
| `docs/TEST_CERTIFICATION.md` | Test coverage (platform-independent) |
| `docs/PRE_FABRICATION_FAILURE_ANALYSIS.md` | Failure analysis (platform-independent) |
| `docs/PROTOTYPE_FABRICATION_CERTIFICATE.md` | Certification (platform-independent) |
| `docs/BLOCKING_ISSUES.md` | Current blocker register |
| `hardware/pcb/README.md` | PCB design inputs (netlist XML) |

### 6.4 Superseded Documents (Add Banner, Do Not Use)

All documents listed in §3.1–3.3 should receive the following banner at the top:

```
> **SUPERSEDED:** This document describes pre-freeze hardware (ESP32-S3 + SX1262 + LiFePO4).
> The frozen V1 hardware baseline is: ESP32-WROOM-32 + E22-400T22S (433 MHz) + Li-ion.
> See `docs/V1_Hardware_Integration_Package.md` for the authoritative hardware reference.
> This document is preserved for audit trail purposes only.
```

### 6.5 Archived Documents (Leave in Archive)

| Document | Location |
|---|---|
| V0 README | `hardware/archive/README_V0.md` |
| V0 BOM | `hardware/archive/bill_of_materials_V0.md` |

---

## 7. Governance Statement

> **THE FROZEN V1 HARDWARE BASELINE IS THE ONLY AUTHORITATIVE HARDWARE ARCHITECTURE FOR ALL FUTURE DESIGN WORK.**
>
> Any document that references ESP32-S3, SX1262, BME280, MS5837, LiFePO4, CN3152, TPS61023, E22-900M30S, 865 MHz, or 915 MHz as the *current* or *frozen* hardware is **superseded** and must not be used for:
>
> - Component procurement
> - Schematic capture
> - PCB layout
> - Firmware development
> - Test procedure creation
> - Deployment planning
>
> The only authoritative sources for V1 hardware are:
> 1. `docs/V1_Hardware_Integration_Package.md` (primary)
> 2. `docs/HARDWARE_INTEGRATION_PACKAGE_V1.md` (pin map, migration)
> 3. `docs/WIRING_DOCUMENTATION_V1.md` (wiring diagrams)
> 4. `docs/V1_Schematic_Requirements.md` (schematic input)
> 5. This document (`docs/SUPERSEDED_ARCHITECTURE_INDEX.md`)

---

**END OF SUPERSEDED ARCHITECTURE INDEX**
