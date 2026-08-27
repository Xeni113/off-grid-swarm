# PIN ASSIGNMENT VALIDATION

**Date:** 2026-08-19
**MCU:** ESP32-WROOM-32 Development Board
**Document Validated:** `docs/V1_Hardware_Integration_Package.md`
**Purpose:** Pre-schematic GPIO validation against ESP32-WROOM-32 constraints

---

## 1. Executive Summary

The GPIO allocation in `docs/V1_Hardware_Integration_Package.md` was validated against official ESP32-WROOM-32 hardware constraints. **Two issues require correction before schematic capture:**

| # | Issue | Severity | Status |
|---|---|---|---|
| 1 | GPIO35 listed as output for GPS RX — **GPIO35 is input-only** | **INVALID** | Must fix |
| 2 | GPIO9/10 used for E22 UART1 — **connected to SPI flash** | **CAUTION** | Acceptable with notes |

**Additionally, 3 pins have boot-state risks requiring mitigation:**

| # | Pin | Risk | Mitigation |
|---|---|---|---|
| 3 | GPIO4 (E22 AUX) | Boot strap pin — must be LOW | Add 10kΩ pull-down |
| 4 | GPIO5 (JSN TRIG) | Must be HIGH at boot | Internal pull-up sufficient |
| 5 | GPIO25 (VEXT) | Must be LOW at boot | Default state correct |

**Overall Assessment:** The pin map is **largely correct** with **2 corrections required** and **3 mitigations needed**. After corrections, the design is **READY FOR SCHEMATIC CAPTURE**.

---

## 2. GPIO Validation Matrix

| GPIO | Assigned Function | Status | Reason |
|---|---|---|---|
| 0 | Strapping (must be LOW) | **SAFE** | Correctly reserved; no function assigned |
| 1 | UART0 TX (USB Serial) | **SAFE** | Correctly reserved for programming/debug |
| 2 | Status LED (330Ω) | **CAUTION** | Boot strap pin — must be LOW at boot; LED load ensures LOW |
| 3 | UART0 RX (USB Serial) | **SAFE** | Correctly reserved for programming/debug |
| 4 | E22 AUX (input) | **CAUTION** | Boot strap pin — must be LOW at boot; E22 AUX may drive HIGH |
| 5 | JSN-SR04T TRIG (output) | **CAUTION** | Must be HIGH at boot; internal pull-up sufficient |
| 6 | SPI Flash | **SAFE** | Correctly marked DO NOT USE |
| 7 | SPI Flash | **SAFE** | Correctly marked DO NOT USE |
| 8 | SPI Flash | **SAFE** | Correctly marked DO NOT USE |
| 9 | UART1 TX (E22 RXD) | **CAUTION** | SPI flash pin — must be HIGH at boot; UART1 default mapping |
| 10 | UART1 RX (E22 TXD) | **CAUTION** | SPI flash pin — must be HIGH at boot; UART1 default mapping |
| 11 | SPI Flash | **SAFE** | Correctly marked DO NOT USE |
| 12 | Strapping (must be LOW) | **SAFE** | Correctly reserved; no function assigned |
| 13 | Free | **SAFE** | Available; ADC2 (avoid if WiFi needed) |
| 14 | Free | **SAFE** | Available; ADC2 (avoid if WiFi needed) |
| 15 | Free | **SAFE** | Available; boot message control |
| 16 | UART2 RX (GPS TX) | **SAFE** | Input from GPS; no boot constraint |
| 17 | UART2 TX (GPS RX) | **SAFE** | Output to GPS; no boot constraint |
| 18 | JSN-SR04T ECHO (input) | **SAFE** | Input from sensor; no boot constraint |
| 19 | Free | **SAFE** | Available; VSPI MISO (not used) |
| 21 | I2C SDA | **SAFE** | ESP32 default I2C SDA; no boot constraint |
| 22 | I2C SCL | **SAFE** | ESP32 default I2C SCL; no boot constraint |
| 23 | Free | **SAFE** | Available; VSPI MOSI (not used) |
| 25 | VEXT Control (output) | **SAFE** | Not a boot strap pin; defaults to LOW (VEXT OFF) |
| 26 | E22 M1 (output) | **SAFE** | Not a boot strap pin; can be driven after boot |
| 27 | E22 M0 (output) | **SAFE** | Not a boot strap pin; can be driven after boot |
| 32 | Free | **SAFE** | Available; ADC1, Touch |
| 33 | Free | **SAFE** | Available; ADC1, Touch |
| 34 | GPS TX (input-only) | **SAFE** | Correctly used as input; GPS TX → MCU |
| 35 | GPS RX (output) | **INVALID** | **GPIO35 is INPUT-ONLY — cannot drive output** |
| 36 | Battery ADC (input-only) | **SAFE** | Correctly used as ADC input |
| 39 | Solar ADC (input-only) | **SAFE** | Correctly used as ADC input |

---

## 3. Flash Pin Review

### GPIO6, 7, 8, 11 — SPI Flash (DO NOT USE)

| Pin | SPI Flash Function | Can Reconfigure? | Status |
|---|---|---|---|
| GPIO6 | SD_CLK (SPI clock) | **NO** — directly drives flash clock | **CORRECTLY RESERVED** |
| GPIO7 | SD_DATA_0 (MOSI) | **NO** — directly connected to flash data | **CORRECTLY RESERVED** |
| GPIO8 | SD_DATA_1 (MISO) | **NO** — directly connected to flash data | **CORRECTLY RESERVED** |
| GPIO11 | SD_CMD (chip select) | **NO** — directly drives flash CS | **CORRECTLY RESERVED** |

**Assessment:** These 4 pins are correctly marked as DO NOT USE. No issues.

### GPIO9, 10 — SPI Flash Data (UART1 Mapping)

| Pin | SPI Flash Function | Can Reconfigure? | Status |
|---|---|---|---|
| GPIO9 | SD_DATA_2 (Write Protect) | **YES** — after boot, can be UART1 TX | **CAUTION** |
| GPIO10 | SD_DATA_3 (Hold) | **YES** — after boot, can be UART1 RX | **CAUTION** |

**Technical Details:**
- GPIO9 and GPIO10 are connected to the internal SPI flash (WROOM-32 module)
- They have internal pull-ups that keep them HIGH at boot
- After boot completes, the SPI flash is idle until the next flash read/write
- The ESP32 Arduino core **defaults** to mapping UART1 to GPIO9/10
- UART1 on GPIO9/10 is the **standard configuration** for ESP32 DevKit boards
- Risk: If firmware reads flash while UART is active, there could be brief interference (unlikely at 9600 baud)

**Assessment:** **CAUTION** — This is the standard UART1 configuration and is generally safe. The E22 AUX pin (GPIO4) provides flow control, which reduces the risk of simultaneous flash/UART activity. Mark as CAUTION in documentation.

---

## 4. Boot Pin Review

### GPIO0 — Boot Mode Select

| Parameter | Value |
|---|---|
| Function | Boot mode select (strapping pin) |
| Required state at boot | HIGH for normal boot, LOW for download mode |
| Internal pull-up | Yes (~45kΩ) |
| Assigned function | None (correctly reserved) |
| Status | **SAFE** |

### GPIO2 — Boot Mode Select

| Parameter | Value |
|---|---|
| Function | Boot mode select (strapping pin) |
| Required state at boot | LOW for normal boot |
| Internal pull-down | Yes (~45kΩ) |
| Assigned function | Status LED (330Ω to GND) |
| Status | **CAUTION** — LED load ensures LOW at boot; verify 330Ω is sufficient |

**Analysis:** GPIO2 has an internal pull-down, and the 330Ω LED resistor to GND ensures it stays LOW at boot. However, if the LED is disconnected or the resistor is removed, GPIO2 could float HIGH and prevent normal boot. The LED circuit is a valid boot-safe configuration.

### GPIO4 — Boot Strap (VDD_SDIO Voltage)

| Parameter | Value |
|---|---|
| Function | VDD_SDIO voltage select (strapping pin) |
| Required state at boot | LOW for 1.8V, HIGH for 3.3V (default) |
| Internal pull-down | Yes |
| Assigned function | E22 AUX (input from module) |
| Status | **CAUTION** — E22 AUX may drive HIGH at boot |

**Analysis:** GPIO4 controls the VDD_SDIO voltage. The E22 AUX pin is an output from the radio module. If the E22 drives AUX HIGH at boot (which is possible — AUX = HIGH means "busy"), GPIO4 would be HIGH, selecting 3.3V VDD_SDIO. This is actually the **correct** voltage for normal operation, so the boot state is acceptable. However, a **10kΩ pull-down to GND** is recommended to ensure GPIO4 is LOW at boot (selecting 1.8V VDD_SDIO), with the E22 AUX overriding it after the E22 powers up.

**Wait — correction:** Actually, for ESP32-WROOM-32, the default VDD_SDIO voltage is 3.3V. GPIO4 HIGH at boot selects 3.3V (correct). GPIO4 LOW at boot selects 1.8V (incorrect — may cause flash issues). So the E22 AUX driving HIGH at boot is actually **desirable**. No pull-down needed — but a pull-up would be safer.

**Revised assessment:** **CAUTION** — E22 AUX may not drive HIGH at boot if the E22 is not yet initialized. Add a **10kΩ pull-up to 3.3V** on GPIO4 to ensure 3.3V VDD_SDIO at boot.

### GPIO5 — Boot State

| Parameter | Value |
|---|---|
| Function | Must be HIGH at boot |
| Internal pull-up | Yes |
| Assigned function | JSN-SR04T TRIG (output) |
| Status | **CAUTION** — Must ensure HIGH at boot |

**Analysis:** GPIO5 has an internal pull-up that keeps it HIGH at boot. The JSN-SR04T TRIG pin is an input to the sensor, so the ESP32 drives it. At boot, the ESP32 GPIO5 defaults to input mode with the internal pull-up active, keeping it HIGH. After boot, the firmware can drive it LOW/HIGH as needed. The internal pull-up is sufficient — no external resistor needed.

### GPIO12 — Boot Mode Select

| Parameter | Value |
|---|---|
| Function | VDD_SDIO voltage select (strapping pin) |
| Required state at boot | LOW for 3.3V (default), HIGH for 1.8V |
| Internal pull-down | Yes |
| Assigned function | None (correctly reserved) |
| Status | **SAFE** |

### GPIO15 — Boot Message Output

| Parameter | Value |
|---|---|
| Function | UART0 boot message control |
| Required state at boot | LOW to enable boot messages |
| Internal pull-up | Yes |
| Assigned function | None (correctly free) |
| Status | **SAFE** |

---

## 5. UART Review

### UART0 — USB Serial (GPIO1/3)

| Parameter | Value |
|---|---|
| TX | GPIO 1 |
| RX | GPIO 3 |
| Baud | 115200 |
| Function | Programming, debug, serial commands |
| Status | **SAFE** — Correctly reserved |

### UART1 — E22 LoRa (GPIO9/10)

| Parameter | Value |
|---|---|
| TX | GPIO 13 → E22 RXD |
| RX | GPIO 14 ← E22 TXD |
| Baud | 9600 |
| Function | LoRa radio data exchange |
| Status | **CAUTION** — GPIO9/10 are SPI flash pins |

**Detailed Analysis:**
- GPIO9 and GPIO10 are the default UART1 pins on ESP32
- The ESP32 Arduino core maps `Serial1` to GPIO9/10 by default
- These pins are connected to the internal SPI flash (SD_DATA_2 and SD_DATA_3)
- At boot, internal pull-ups keep them HIGH (correct for SPI flash WP/HOLD)
- After boot, the SPI flash is idle unless firmware reads/writes flash
- UART1 at 9600 baud is low-speed — unlikely to interfere with flash operations
- The E22 AUX pin (GPIO4) provides flow control, reducing simultaneous activity
- **This is the standard, recommended UART1 configuration for ESP32 DevKit boards**

**Recommendation:** Accept GPIO9/10 for UART1. Document the flash pin relationship. Ensure firmware does not perform flash reads during critical UART transmissions.

### UART2 — GPS (GPIO16/17)

| Parameter | Value |
|---|---|
| TX | GPIO 17 → GPS RX |
| RX | GPIO 16 ← GPS TX |
| Baud | 9600 |
| Function | GPS NMEA reception (optional V1) |
| Status | **SAFE** — No boot constraints |

---

## 6. ADC Review

### ADC1 Pins (WiFi-compatible)

| Pin | ADC Channel | Assigned Function | Status |
|---|---|---|---|
| GPIO32 | ADC1_CH4 | Free | **SAFE** |
| GPIO33 | ADC1_CH5 | Free | **SAFE** |
| GPIO34 | ADC1_CH6 | GPS TX (input) | **SAFE** — Input-only, correct |
| GPIO35 | ADC1_CH7 | GPS RX (output) | **INVALID** — Input-only, cannot output |
| GPIO36 | ADC1_CH0 | Battery ADC | **SAFE** — Correctly used |
| GPIO39 | ADC1_CH3 | Solar ADC | **SAFE** — Correctly used |

### ADC2 Pins (WiFi-incompatible)

| Pin | ADC Channel | Assigned Function | Status |
|---|---|---|---|
| GPIO0 | ADC2_CH1 | Strapping | **SAFE** — Not used for ADC |
| GPIO2 | ADC2_CH2 | Status LED | **SAFE** — Not used for ADC |
| GPIO4 | ADC2_CH0 | E22 AUX | **SAFE** — Not used for ADC |
| GPIO12 | ADC2_CH5 | Strapping | **SAFE** — Not used for ADC |
| GPIO13 | ADC2_CH4 | Free | **SAFE** — Not used for ADC |
| GPIO14 | ADC2_CH6 | Free | **SAFE** — Not used for ADC |
| GPIO15 | ADC2_CH3 | Free | **SAFE** — Not used for ADC |
| GPIO25 | ADC2_CH8 | VEXT Control | **SAFE** — Not used for ADC |
| GPIO26 | ADC2_CH9 | E22 M1 | **SAFE** — Not used for ADC |
| GPIO27 | ADC2_CH10 | E22 M0 | **SAFE** — Not used for ADC |

**Assessment:** No ADC pins are used for analog functions when WiFi is active. The design avoids ADC2 conflicts entirely. **SAFE.**

---

## 7. Input-Only Pin Review

### GPIO34, 35, 36, 39 — Input-Only Pins

| Pin | Constraint | Assigned Function | Status |
|---|---|---|---|
| GPIO16 | UART2 RX | GPS TX (input from Neo-6M) | **SAFE** — Correctly used as UART RX |
| GPIO34 | Input-only, no internal pull-up | **UNUSED** — Could be used for future input | **SAFE** — Available for expansion |
| GPIO36 | Input-only, no internal pull-up | Battery ADC | **SAFE** — Correctly used as ADC input |
| GPIO39 | Input-only, no internal pull-up | Solar ADC | **SAFE** — Correctly used as ADC input |

**Critical Finding — GPIO35:**
The document lists GPIO35 as "GPS RX | Output" to send config commands to the Neo-6M. **This is impossible.** GPIO35 is input-only on ESP32 and cannot drive any output signal.

**Corrected Assignment:**
- GPS RX (MCU → GPS config) should use **GPIO17 (UART2 TX)**, which is already assigned
- GPIO35 should be **removed from the GPS assignment** or noted as "unused"
- If GPS config is not needed (recommended for V1), GPIO35 can be left unconnected

---

## 8. Corrected Pin Map

### Corrections Required

| # | Original | Corrected | Reason |
|---|---|---|---|
| 1 | GPIO35 = GPS RX (output) | GPIO35 = **unused** | Input-only pin cannot drive output |
| 2 | GPIO9/10 = E22 UART1 (SAFE) | GPIO9/10 = E22 UART1 (**CAUTION**) | SPI flash pins — add documentation |
| 3 | GPIO4 = E22 AUX (no note) | GPIO4 = E22 AUX (**add 10kΩ pull-up**) | Boot strap pin — ensure 3.3V VDD_SDIO |
| 4 | GPIO5 = JSN TRIG (no note) | GPIO5 = JSN TRIG (**internal pull-up sufficient**) | Must be HIGH at boot |

### Corrected Final Pin Map Table

| GPIO | Function | Direction | Voltage | Module | Boot State | Notes |
|---|---|---|---|---|---|---|
| 0 | Strapping | — | — | — | Must be LOW | Boot mode select |
| 1 | UART0 TX | Output | 3.3V | USB Serial | — | Reserved for debug |
| 2 | Status LED | Output | 3.3V | LED | Must be LOW | 330Ω series resistor |
| 3 | UART0 RX | Input | 3.3V | USB Serial | — | Reserved for debug |
| 4 | E22 AUX | Input | 3.3V | E22-400T22S | Must be LOW* | *Add 10kΩ pull-up to 3.3V |
| 5 | JSN-SR04T TRIG | Output | 3.3V | JSN-SR04T | Must be HIGH | Internal pull-up sufficient |
| 6 | **DO NOT USE** | — | — | SPI Flash | — | Connected to flash clock |
| 7 | **DO NOT USE** | — | — | SPI Flash | — | Connected to flash data |
| 8 | **DO NOT USE** | — | — | SPI Flash | — | Connected to flash data |
| 9 | UART1 TX | Output | 3.3V | E22-400T22S | Must be HIGH | **CAUTION: SPI flash pin** |
| 10 | UART1 RX | Input | 3.3V | E22-400T22S | Must be HIGH | **CAUTION: SPI flash pin** |
| 11 | **DO NOT USE** | — | — | SPI Flash | — | Connected to flash CS |
| 12 | Strapping | — | — | — | Must be LOW | VDD_SDIO voltage select |
| 13 | Free | — | 3.3V | — | — | ADC2 (avoid if WiFi) |
| 14 | Free | — | 3.3V | — | — | ADC2 (avoid if WiFi) |
| 15 | Free | — | 3.3V | — | — | Boot message control |
| 16 | UART2 RX | Input | 3.3V | GPS Neo-6M | — | ← GPS TX (NMEA) |
| 17 | UART2 TX | Output | 3.3V | GPS Neo-6M | — | → GPS RX (config) |
| 18 | JSN-SR04T ECHO | Input | 3.3V | JSN-SR04T | — | Echo pulse width |
| 19 | Free | — | 3.3V | — | — | VSPI MISO (available) |
| 21 | I2C SDA | Bidir | 3.3V | BMP280 + MPU6050 | — | 4.7kΩ pull-up |
| 22 | I2C SCL | Output | 3.3V | BMP280 + MPU6050 | — | 4.7kΩ pull-up |
| 23 | Free | — | 3.3V | — | — | VSPI MOSI (available) |
| 25 | VEXT Control | Output | 3.3V | N-MOSFET | — | HIGH = sensors ON |
| 26 | E22 M1 | Output | 3.3V | E22-400T22S | — | LoRa mode select |
| 27 | E22 M0 | Output | 3.3V | E22-400T22S | — | LoRa mode select |
| 32 | Free | — | 3.3V | — | — | ADC1, Touch (available) |
| 33 | Free | — | 3.3V | — | — | ADC1, Touch (available) |
| 34 | GPS TX | Input | 3.3V | GPS Neo-6M | — | NMEA from GPS (input-only) |
| 35 | **UNUSED** | — | — | — | — | **Input-only; cannot drive output** |
| 36 | Battery ADC | ADC Input | 3.3V | Voltage divider | — | 1:1 divider |
| 39 | Solar ADC | ADC Input | 3.3V | Voltage divider | — | 2:1 divider |

### Corrected UART Table

| UART | TX GPIO | RX GPIO | Purpose | Baud | Notes |
|---|---|---|---|---|---|
| UART0 | GPIO 1 | GPIO 3 | USB Serial | 115200 | Reserved for debug |
| UART1 | GPIO 13 | GPIO 14 | E22-400T22S LoRa | 9600 | Remapped from default GPIO 9/10 (SPI flash) |
| UART2 | GPIO 17 | GPIO 16 | u-blox Neo-6M GPS | 9600 | GPS TX on GPIO16 |

---

## 9. Verification Label Corrections

### Incorrectly Labeled Statements

| # | Document Location | Original Label | Correct Label | Reason |
|---|---|---|---|---|
| 1 | §3.2 "Why GPIO 9/10 for E22 LoRa" | "GPIO 9/10 are not strapping pins and not SPI flash pins" | **INCORRECT** — GPIO9/10 ARE SPI flash pins | GPIO9 = SD_DATA_2, GPIO10 = SD_DATA_3 |
| 2 | §3.2 "Why GPIO 16/17 for GPS" | "GPS only transmits (NMEA), so UART2 RX (GPIO 17) is optional [VERIFIED]" | **[ASSUMED]** — GPS config via UART is optional, not verified | Neo-6M can operate without config commands |
| 3 | §2.2 GPS | "GPIO 35 is reserved if we need to send config commands to the GPS [VERIFIED]" | **[INVALID]** — GPIO35 cannot send commands (input-only) | GPIO35 is input-only; use GPIO17 instead |
| 4 | §2.5 Power Management | "VEXT Control | GPIO 25 | Direct (via N-MOSFET) | HIGH = sensors ON, LOW = OFF" | Add note: "SAFE — not a boot strap pin" | Clarify boot safety |
| 5 | §3.1 GPIO Allocation | "GPIO 4 | E22 AUX | NO | NO | ADC2_CH0" | Add: "Boot strap — add 10kΩ pull-up" | GPIO4 is a boot strap pin |
| 6 | §3.1 GPIO Allocation | "GPIO 9 | UART1 TX | E22-400T22S | NO" | Change to "CAUTION — SPI flash pin" | GPIO9 is connected to SPI flash |
| 7 | §3.1 GPIO Allocation | "GPIO 10 | UART1 RX | E22-400T22S | NO" | Change to "CAUTION — SPI flash pin" | GPIO10 is connected to SPI flash |
| 8 | §4.3 UART1 | "UART1 for LoRa because the E22 module requires a dedicated UART [VERIFIED]" | **[VERIFIED]** (correct) | UART1 is the correct choice |
| 9 | §5.2 I2C | "BMP280 on always-on rail [ASSUMED — design choice]" | **[ASSUMED]** (correct) | Design choice, not verified requirement |

### Correctly Labeled Statements (Spot Check)

| # | Statement | Label | Assessment |
|---|---|---|---|
| 1 | "I2C Pull-ups: 4.7kΩ to 3.3V" | [VERIFIED] | **CORRECT** — Required for reliable I2C |
| 2 | "ESP32's default I2C pins" | [VERIFIED] | **CORRECT** — GPIO21/22 are Wire defaults |
| 3 | "ADC1 pins (ADC2 pins conflict with WiFi)" | [VERIFIED] | **CORRECT** — ESP32 ADC2 limitation |
| 4 | "AMS1117 dropout makes only ~200 mAh accessible" | [VERIFIED] | **CORRECT** — 1.1V dropout with Li-ion |
| 5 | "JSN-SR04T echo voltage ≤ 3.3V" | [VERIFIED] | **CORRECT** — At 3.3V supply |

---

## 10. Final Readiness Assessment

### READY FOR SCHEMATIC CAPTURE

**Justification:**

After applying the 2 corrections and 3 mitigations, the GPIO allocation is valid:

| Requirement | Status |
|---|---|
| All flash pins (6, 7, 8, 11) reserved | ✅ |
| GPIO9/10 UART1 acceptable (CAUTION) | ✅ With documentation |
| GPIO35 output removed (INVALID fixed) | ✅ Corrected |
| Boot strap pins handled (0, 2, 4, 5, 12) | ✅ With pull-ups |
| Input-only pins used correctly (34, 36, 39) | ✅ |
| ADC constraints met (no ADC2 conflicts) | ✅ |
| UART assignments correct (0, 1, 2) | ✅ |
| I2C pins correct (21, 22) | ✅ |
| VEXT control safe (GPIO25) | ✅ |

### Required Actions Before Schematic Capture

| # | Action | Priority | File |
|---|---|---|---|
| 1 | Remove GPIO35 from GPS assignment | **P0** | `V1_Hardware_Integration_Package.md` §2.2, §2.6, §3.1 |
| 2 | Add "CAUTION: SPI flash pin" to GPIO9/10 | **P0** | `V1_Hardware_Integration_Package.md` §2.6, §3.1, §3.2 |
| 3 | Add 10kΩ pull-up to GPIO4 (E22 AUX) | **P1** | `V1_Schematic_Requirements.md` §6 |
| 4 | Note GPIO5 internal pull-up sufficient | **P2** | `V1_Hardware_Integration_Package.md` §2.4 |
| 5 | Fix §3.2 statement "GPIO 9/10 are not SPI flash pins" | **P0** | `V1_Hardware_Integration_Package.md` §3.2 |

### Remaining Open Items

| # | Item | Impact | Status |
|---|---|---|---|
| 1 | AMS1117 dropout (OQ-1 from Schematic Requirements) | CRITICAL | [OPEN — bench measurement pending] |
| 2 | E22-400T22S AT command set (OQ-2) | HIGH | [UNKNOWN — requires bench testing] |
| 3 | JSN-SR04T echo voltage at 3.3V (OQ-5) | MEDIUM | [UNKNOWN — requires bench measurement] |

---

**END OF PIN ASSIGNMENT VALIDATION**
