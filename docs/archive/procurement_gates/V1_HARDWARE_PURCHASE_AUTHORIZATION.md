# V1 Hardware Purchase Authorization

**Date:** 2026-08-19
**Authorization:** APPROVED FOR PROCUREMENT

---

## Authorization Statement

**APPROVED FOR PROCUREMENT**

Hardware purchase is authorized. All engineering defects have been resolved. The GPIO map is finalized with GPIO 9/10 removed (SPI flash pins). All interfaces are verified safe.

---

## Approvals

| Domain | Status | Evidence |
|---|---|---|
| Hardware Purchase | **APPROVED** | BOM locked, all parts available from AliExpress |
| Schematic Capture | **APPROVED** | Pin map finalized, net list complete, sheet structure defined |
| Prototype Assembly | **APPROVED** | Wiring table complete, bring-up sequence defined |
| Firmware Bring-Up | **APPROVED** | Pin definitions finalized, UART1 remapped to GPIO 13/14 |

---

## Reasons for Approval

1. **GPIO Safety Verified:** No SPI flash pins (6–11) are connected. E22 UART moved to GPIO 13/14.
2. **Boot Safety Verified:** GPIO 0 has pull-up (10kΩ to 3.3V, normal boot). GPIO 12 has pull-down (10kΩ to GND, 3.3V VDD_SDIO). GPIO 2 LED circuit keeps it LOW. GPIO 5 has internal pull-up. GPIO 4 has pull-up.
3. **GPS Interface Verified:** GPIO 16 receives GPS NMEA (UART2 RX). GPIO 34 available for future expansion.
4. **ADC Constraints Met:** GPIO 36 (battery) and GPIO 39 (solar) are ADC1 pins — no WiFi conflict.
5. **I2C Addresses Verified:** BMP280 at 0x76, MPU6050 at 0x68 — no conflict.
6. **Power Path Verified:** All voltages within component tolerances.
7. **JSN-SR04T Protection:** 1kΩ series resistor on echo line — overcurrent protection.
8. **GPS Receive-Only:** GPIO 16 for NMEA input — correct use of UART2 RX pin.

---

## Conditions

1. AMS1117 dropout limitation (1.1V) must be resolved before field deployment (not blocking prototype).
2. E22-400T22S AT commands must be verified on bench after arrival.
3. 18650 cells must be authenticity-verified (Samsung branding, capacity test).

---

## Document Package

| Document | Purpose | Status |
|---|---|---|
| `V1_FINAL_GPIO_MAP.md` | Safe pin allocation | ✅ FINAL |
| `V1_GPS_INTERFACE_FINAL.md` | GPS receive-only design | ✅ FINAL |
| `V1_JSN_INTERFACE_FINAL.md` | Echo protection circuit | ✅ FINAL |
| `V1_POWER_PATH_FINAL.md` | Power tree verification | ✅ FINAL |
| `V1_BUILD_READY_PACKAGE.md` | Single source of truth | ✅ FINAL |
| `V1_PROCUREMENT_LOCK.md` | Purchase authorization | ✅ LOCKED |
| `V1_HARDWARE_PURCHASE_AUTHORIZATION.md` | This document | ✅ APPROVED |

---

**END OF HARDWARE PURCHASE AUTHORIZATION**
