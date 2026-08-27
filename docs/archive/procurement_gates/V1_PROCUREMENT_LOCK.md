# V1 Procurement Lock

**Date:** 2026-08-19
**Status:** LOCKED — Approved for Purchase

---

## Approved Components

| # | Component | Part | Qty | Spares | Total | Critical | Long Lead |
|---|---|---|---|---|---|---|---|
| 1 | ESP32-WROOM-32 DevKit | ESP32-WROOM-32 | 1 | 1 | 2 | ✅ | — |
| 2 | EBYTE E22-400T22S | E22-400T22S | 1 | 1 | 2 | ✅ | — |
| 3 | BMP280 | BMP280 | 1 | 1 | 2 | — | — |
| 4 | MPU-6050 | GY-521 | 1 | 1 | 2 | — | — |
| 5 | JSN-SR04T | JSN-SR04T-2.0 | 1 | 1 | 2 | — | — |
| 6 | Neo-6M GPS | NEO-6M | 1 | 0 | 1 | — | — |
| 7 | 18650 Battery | INR18650-30Q | 1 | 1 | 2 | ✅ | — |
| 8 | DW01A+FS8205A | DW01A-FS8205A | 1 | 1 | 2 | — | — |
| 9 | CN3065 Charger | CN3065 | 1 | 1 | 2 | — | — |
| 10 | AMS1117-3.3 | AMS1117-3.3 | 1 | 2 | 3 | — | — |
| 11 | Solar Panel | 5W 6V | 1 | 0 | 1 | — | — |
| 12 | 433 MHz Antenna | 433-6dBi-SMA | 1 | 1 | 2 | ✅ | — |
| 13 | SS14 Diode | SS14 | 1 | 2 | 3 | — | — |
| 14 | Polyfuse | MF-MSMF100 | 1 | 2 | 3 | — | — |

---

## Parts Requiring Authenticity Verification

| Part | Risk | Verification Method |
|---|---|---|
| INR18650-30Q | Counterfeit cells | Verify Samsung branding, check capacity with load test |
| E22-400T22S | Wrong frequency variant | Verify 433 MHz listing (not 868/915) |
| BMP280 | BME280 confusion | Verify part marking, SDO pin to GND = 0x76 |
| Neo-6M | Clone modules | Verify u-blox branding |

---

## Parts Requiring Bench Verification After Arrival

| Part | Test | Pass Criteria |
|---|---|---|
| E22-400T22S | AT command test | "AT" → "OK" |
| BMP280 | I2C scan | Detected at 0x76 |
| MPU6050 | I2C scan | Detected at 0x68 |
| JSN-SR04T | Distance test | 500mm target reads 490–510mm |
| Neo-6M | NMEA output | $GPGGA received |
| INR18650-30Q | Voltage check | 3.6–3.7V (storage voltage) |
| CN3065 | Charging test | Charges to 4.2V |

---

**END OF PROCUREMENT LOCK**
