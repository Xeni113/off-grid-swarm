# V1 Procurement Package

**Date:** 2026-08-19
**Hardware Freeze:** V1.0 — FINAL
**Purpose:** Complete procurement list for V1 prototype build

---

## 1. Bill of Materials — Core Electronics

| # | Component | Part Number | Qty | Unit Cost | Total | Supplier | Priority | Notes |
|---|---|---|---|---|---|---|---|---|
| 1 | ESP32-WROOM-32 DevKit | ESP32-WROOM-32 | 1 | $3.00 | $3.00 | AliExpress | **Required** | Main MCU |
| 2 | EBYTE E22-400T22S | E22-400T22S | 1 | $2.50 | $2.50 | AliExpress | **Required** | 433 MHz LoRa UART |
| 3 | u-blox Neo-6M GPS | NEO-6M | 1 | $3.00 | $3.00 | AliExpress | **Optional** | GPS (optional V1) |
| 4 | BMP280 Barometer | BMP280 | 1 | $1.00 | $1.00 | AliExpress | **Required** | I2C 0x76 |
| 5 | MPU-6050 IMU | GY-521 | 1 | $1.50 | $1.50 | AliExpress | **Required** | I2C 0x68 |
| 6 | JSN-SR04T Ultrasonic | JSN-SR04T-2.0 | 1 | $2.00 | $2.00 | AliExpress | **Required** | Waterproof water level |

**Core Electronics Subtotal:** $13.00

---

## 2. Bill of Materials — Power System

| # | Component | Part Number | Qty | Unit Cost | Total | Supplier | Priority | Notes |
|---|---|---|---|---|---|---|---|---|
| 7 | Samsung INR18650-30Q | INR18650-30Q | 1 | $3.00 | $3.00 | AliExpress | **Required** | 3000mAh Li-ion |
| 8 | DW01A + FS8205A | DW01A-FS8205A | 1 | $0.50 | $0.50 | AliExpress | **Required** | Li-ion protection |
| 9 | CN3065 Solar Charger | CN3065 | 1 | $1.00 | $1.00 | AliExpress | **Required** | Li-ion CC/CV |
| 10 | AMS1117-3.3 | AMS1117-3.3 | 1 | $0.20 | $0.20 | AliExpress | **Required** | 3.3V LDO |
| 11 | 5W 6V Solar Panel | 5W-6V | 1 | $5.00 | $5.00 | AliExpress | **Required** | Power source |
| 12 | 433 MHz SMA Antenna | 433-6dBi-SMA | 1 | $2.00 | $2.00 | AliExpress | **Required** | Matched to E22 |

**Power System Subtotal:** $11.70

---

## 3. Bill of Materials — Passive Components

| # | Component | Value | Package | Qty | Unit Cost | Total | Supplier | Priority | Notes |
|---|---|---|---|---|---|---|---|---|---|
| 13 | Resistor | 4.7kΩ ±5% | 0805 | 2 | $0.01 | $0.02 | — | **Required** | I2C pull-ups |
| 14 | Resistor | 100kΩ ±1% | 0805 | 2 | $0.01 | $0.02 | — | **Required** | Battery ADC divider |
| 15 | Resistor | 200kΩ ±1% | 0805 | 1 | $0.01 | $0.01 | — | **Required** | Solar ADC divider |
| 16 | Resistor | 330Ω ±5% | 0805 | 1 | $0.01 | $0.01 | — | **Required** | Status LED |
| 17 | Resistor | 10kΩ ±5% | 0805 | 5 | $0.01 | $0.05 | — | **Required** | Boot/E22 pull-downs, AUX pull-up |
| 18 | Capacitor | 100nF ceramic | 0805 | 3 | $0.02 | $0.06 | — | **Required** | Decoupling (E22, BMP280, AMS1117) |
| 19 | Capacitor | 10µF ceramic | 0805 | 1 | $0.05 | $0.05 | — | **Required** | AMS1117 input |
| 20 | Capacitor | 22µF ceramic | 0805 | 1 | $0.08 | $0.08 | — | **Required** | AMS1117 output |
| 21 | Capacitor | 100µF electrolytic | 6.3×5.4mm | 1 | $0.10 | $0.10 | — | **Recommended** | V3V3 bulk |

**Passive Components Subtotal:** $0.39

---

## 4. Bill of Materials — Protection

| # | Component | Part Number | Qty | Unit Cost | Total | Supplier | Priority | Notes |
|---|---|---|---|---|---|---|---|---|
| 22 | SS14 Schottky Diode | SS14 | 1 | $0.10 | $0.10 | AliExpress | **Required** | Solar reverse blocking |
| 23 | 1A Resettable Polyfuse | MF-MSMF100 | 1 | $0.30 | $0.30 | AliExpress | **Required** | Overcurrent protection |

**Protection Subtotal:** $0.40

---

## 5. Bill of Materials — Connectors

| # | Component | Type | Qty | Unit Cost | Total | Supplier | Priority | Notes |
|---|---|---|---|---|---|---|---|---|
| 24 | JST-PH-2 | 2-pin female | 2 | $0.10 | $0.20 | AliExpress | **Required** | Battery + Solar |
| 25 | Pin Header | 2.54mm male | 40 | $0.50 | $0.50 | AliExpress | **Required** | Sensor connections |
| 26 | Pin Socket | 2.54mm female | 20 | $0.30 | $0.30 | AliExpress | **Required** | Module sockets |
| 27 | USB Micro-B | On DevKit | — | — | — | — | **Included** | Programming |

**Connectors Subtotal:** $1.00

---

## 6. Bill of Materials — LEDs

| # | Component | Color | Qty | Unit Cost | Total | Supplier | Priority | Notes |
|---|---|---|---|---|---|---|---|---|
| 28 | 3mm LED | Green | 1 | $0.05 | $0.05 | — | **Required** | Status indicator |

**LEDs Subtotal:** $0.05

---

## 7. Bill of Materials — Development Supplies

| # | Component | Qty | Unit Cost | Total | Supplier | Priority | Notes |
|---|---|---|---|---|---|---|---|
| 29 | Solderless Breadboard | 1 | $2.00 | $2.00 | AliExpress | **Required** | Prototype platform |
| 30 | Jumper Wire Kit | 1 | $1.50 | $1.50 | AliExpress | **Required** | M-M, M-F, F-F |
| 31 | Solid Core Wire | 1 roll | $1.00 | $1.00 | AliExpress | **Recommended** | 22AWG, breadboard |
| 32 | Heat Shrink Tubing | 1 kit | $1.00 | $1.00 | AliExpress | **Recommended** | Assorted sizes |
| 33 | Solder | 1 roll | $2.00 | $2.00 | AliExpress | **Required** | Lead-free, 0.8mm |
| 34 | Flux | 1 bottle | $1.00 | $1.00 | AliExpress | **Recommended** | No-clean flux |

**Development Supplies Subtotal:** $8.50

---

## 8. Procurement Summary

| Category | Subtotal |
|---|---|
| Core Electronics | $13.00 |
| Power System | $11.70 |
| Passive Components | $0.39 |
| Protection | $0.40 |
| Connectors | $1.00 |
| LEDs | $0.05 |
| Development Supplies | $8.50 |
| **TOTAL (per node)** | **$35.04** |

### 8.1 Quantity Planning

| Item | Prototype (1 node) | With Spares (1 node + 20%) | 4-Node Kit |
|---|---|---|---|
| ESP32-WROOM-32 | 1 | 1 | 4 |
| E22-400T22S | 1 | 1 | 4 |
| Neo-6M GPS | 1 | 1 | 4 |
| BMP280 | 1 | 2 | 4 |
| MPU6050 | 1 | 2 | 4 |
| JSN-SR04T | 1 | 1 | 4 |
| 18650 Battery | 1 | 2 | 4 |
| Solar Panel | 1 | 1 | 4 |
| Antenna | 1 | 1 | 4 |

### 8.2 Supplier Strategy

| Supplier | Use Case | Lead Time |
|---|---|---|
| AliExpress | Primary — all components | 7–21 days |
| Amazon | Backup — faster shipping | 2–5 days |
| DigiKey/Mouser | Critical components (genuine parts) | 3–7 days |

### 8.3 Missing Procurement Risks

| Risk | Mitigation |
|---|---|
| E22-400T22S may be out of stock | Order early; verify 433 MHz variant |
| Counterfeit 18650 cells | Buy branded (Samsung, Sony, LG); verify capacity |
| BMP280 vs BME280 confusion | Verify part marking; SDO pin determines address |
| Neo-6M vs Neo-6M GPS confusion | Verify u-blox branding |
| Wrong SMA antenna frequency | Verify 433 MHz listing (not 868/915 MHz) |

---

**END OF PROCUREMENT PACKAGE**
