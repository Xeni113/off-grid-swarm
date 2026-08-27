# Power Analysis — Off-Grid Swarm V1 (Frozen Hardware)

**Date:** 2026-08-19
**Hardware Freeze Version:** V1.0
**Target:** ESP32-WROOM-32 + EBYTE E22-400T22S (433 MHz)

> **CRITICAL:** This analysis supersedes all prior power docs that assumed ESP32-S3 + SX1262 + LiFePO4. The frozen hardware has different components with different power characteristics.

---

## 1. Component Power Specifications

### 1.1 ESP32-WROOM-32

| Mode | Current | Voltage | Power | Notes |
|---|---|---|---|---|
| Active (WiFi ON) | 80-170 mA | 3.3V | 264-561 mW | WiFi TX/RX peaks |
| Active (WiFi OFF) | 20-30 mA | 3.3V | 66-99 mW | CPU active, no radio |
| Modem sleep | 15-20 mA | 3.3V | 49-66 mW | CPU active, WiFi/BT off |
| Light sleep | 0.8-1.0 mA | 3.3V | 2.6-3.3 mW | CPU paused, RAM retained |
| Deep sleep | 10-15 µA | 3.3V | 33-49 µW | RTC only, RAM retained |
| Hibernation | 5-10 µA | 3.3V | 16-33 µW | RTC only, RAM cleared |

**Key:** Deep sleep with RTC timer wake is the primary sleep mode for this application.

### 1.2 EBYTE E22-400T22S

| Mode | Current | Voltage | Power | Notes |
|---|---|---|---|---|
| TX (+22 dBm) | 100-120 mA | 3.3V | 330-396 mW | Maximum power |
| TX (+10 dBm) | 40-50 mA | 3.3V | 132-165 mW | Reduced power |
| RX | 5-8 mA | 3.3V | 16-26 mW | Listening |
| Sleep (M0=1, M1=1) | 1-2 µA | 3.3V | 3-6 µW | Configuration mode |
| Power-down | 0.5-1 µA | 3.3V | 1.6-3.3 µW | Lowest power |

**Key:** E22 must be commanded to sleep via M0/M1 pins or AT command.

### 1.3 BMP280

| Mode | Current | Voltage | Power | Notes |
|---|---|---|---|---|
| Forced mode (1 sample) | 2-3 mA | 3.3V | 6.6-9.9 mW | ~40ms conversion |
| Normal mode (1 Hz) | 2-3 mA | 3.3V | 6.6-9.9 mW | Continuous |
| Sleep | 0.1 µA | 3.3V | 0.33 µW | Lowest power |

### 1.4 MPU6050

| Mode | Current | Voltage | Power | Notes |
|---|---|---|---|---|
| Active (all axes) | 3.9 mA | 3.3V | 12.9 mW | Full operation |
| Low-power accel | 3.9 mA | 3.3V | 12.9 mW | Gyro off |
| Sleep | 5 µA | 3.3V | 16.5 µW | RAM retained |
| Standby | 5 µA | 3.3V | 16.5 µW | Low power |

### 1.5 JSN-SR04T-2.0

| Mode | Current | Voltage | Power | Notes |
|---|---|---|---|---|
| Active (measuring) | 5-10 mA | 3.3V | 16.5-33 mW | ~40ms per reading |
| Idle | 0.5 mA | 3.3V | 1.65 mW | Powered but not measuring |
| VEXT off | 0 µA | — | 0 mW | Completely off |

### 1.6 u-blox Neo-6M (Optional)

| Mode | Current | Voltage | Power | Notes |
|---|---|---|---|---|
| Acquisition (cold) | 45-50 mA | 3.3V | 148-165 mW | 2-5 min to first fix |
| Tracking | 30-35 mA | 3.3V | 99-116 mW | Continuous |
| Power-save | 10-15 mA | 3.3V | 33-49 mW | Reduced update rate |
| Backup | 10 µA | 3.3V | 33 µW | RAM retained |

### 1.7 Voltage Regulator (AMS1117-3.3)

| Parameter | Value | Notes |
|---|---|---|
| Quiescent current | 5 mA | Always flows (VBAT → GND) |
| Dropout voltage | 1.1V | Minimum VBAT = 3.3 + 1.1 = 4.4V |
| Efficiency | ~60-70% | Linear regulator (not switching) |

**⚠ CRITICAL ISSUE:** AMS1117-3.3 has 1.1V dropout. With Li-ion (4.2V max, 3.0V min):
- At 4.2V: VOUT = 3.3V (1.1V dropout, works)
- At 3.7V: VOUT = 3.3V (0.4V dropout, marginal)
- At 3.0V: VOUT = 3.0V - 1.1V = **1.9V (FAILS!)**

**This means the Li-ion battery cannot be discharged below ~4.4V with AMS1117!** This is a **critical design flaw** in the frozen BOM.

### 1.8 CN3065 Charger

| Parameter | Value | Notes |
|---|---|---|
| Input voltage | 4.5-6V | From 6V solar panel |
| Charge current | PROG-set | ~500mA typical |
| Quiescent current | 300 µA | Always flows from battery |
| Termination | 4.2V (CV) | Li-ion termination voltage |

### 1.9 DW01A + FS8205A Protection

| Parameter | Value | Notes |
|---|---|---|
| Over-discharge cutoff | 2.5V | Hard cutoff to protect cell |
| Overcurrent | 3A | Short-circuit protection |
| Quiescent current | 3-6 µA | Always flows |

---

## 2. Power Distribution Architecture

```
┌─────────────────────────────────────────────────────────────────────┐
│                    POWER FLOW DIAGRAM                                │
├─────────────────────────────────────────────────────────────────────┤
│                                                                       │
│  ┌──────────────┐                                                    │
│  │ 5W 6V Solar  │                                                    │
│  │ Panel        │                                                    │
│  └──────┬───────┘                                                    │
│         │                                                            │
│         ▼                                                            │
│  ┌──────────────┐                                                    │
│  │ SS14 Schottky│ (0.3V drop)                                        │
│  └──────┬───────┘                                                    │
│         │                                                            │
│         ▼                                                            │
│  ┌──────────────┐                                                    │
│  │ CN3065       │ (300µA quiescent)                                  │
│  │ Li-ion       │                                                    │
│  │ Charger      │                                                    │
│  └──────┬───────┘                                                    │
│         │                                                            │
│         ▼                                                            │
│  ┌──────────────┐                                                    │
│  │ Samsung      │ (3000mAh, 3.7V nom)                                │
│  │ INR18650-30Q │                                                    │
│  │ + Protection │ (3-6µA quiescent)                                  │
│  └──────┬───────┘                                                    │
│         │                                                            │
│    ┌────┴────┐                                                        │
│    │         │                                                        │
│    ▼         ▼                                                        │
│  ┌────────┐ ┌────────┐                                              │
│  │AMS1117 │ │ CN3065 │ (300µA from battery)                         │
│  │ 3.3V   │ │ Quies. │                                              │
│  │ (5mA)  │ └────────┘                                              │
│  └────┬───┘                                                          │
│       │                                                              │
│       ▼                                                              │
│  ┌──────────────────────────────────────────────┐                    │
│  │ 3.3V Rail (always-on)                        │                    │
│  │ ├── ESP32 (20-30mA active, 10-15µA sleep)    │                    │
│  │ ├── E22 (5-8mA RX, 1-2µA sleep)              │                    │
│  │ └── BMP280 (2-3mA active, 0.1µA sleep)       │                    │
│  └──────────────────────────────────────────────┘                    │
│                                                                       │
│  ┌──────────────────────────────────────────────┐                    │
│  │ VEXT Rail (GPIO 25 controlled, OFF in sleep) │                    │
│  │ ├── MPU6050 (3.9mA active, 5µA sleep)        │                    │
│  │ ├── JSN-SR04T (5-10mA active, 0µA off)       │                    │
│  │ └── Neo-6M (30-50mA active, 10µA backup)     │                    │
│  └──────────────────────────────────────────────┘                    │
│                                                                       │
└─────────────────────────────────────────────────────────────────────┘
```

---

## 3. Current Consumption Budget

### 3.1 Normal Mode (5-minute cycle)

| Phase | Duration | ESP32 | E22 | BMP280 | MPU6050 | JSN | GPS | Total |
|---|---|---|---|---|---|---|---|---|
| Boot + Init | 2s | 30mA | 8mA | 3mA | 4mA | 0mA | 0mA | 45mA |
| Sensor Read | 0.5s | 25mA | 8mA | 3mA | 4mA | 10mA | 0mA | 50mA |
| Packet Encode | 0.1s | 25mA | 8mA | 3mA | 4mA | 0mA | 0mA | 40mA |
| TX Burst | 0.1s | 30mA | 120mA | 3mA | 4mA | 0mA | 0mA | 157mA |
| RX Window | 3s | 25mA | 8mA | 3mA | 4mA | 0mA | 0mA | 40mA |
| Sleep Prep | 0.5s | 25mA | 5mA | 0.1µA | 5µA | 0mA | 0mA | 30mA |
| Deep Sleep | 294.9s | 12µA | 1µA | 0.1µA | 5µA | 0mA | 0mA | 18µA |

**Total active time:** 6.2 seconds
**Total sleep time:** 294.9 seconds (97.9% of cycle)

**Energy per cycle:**
```
Active: 6.2s × 45mA avg = 279 mAs = 0.0775 mAh
Sleep: 294.9s × 18µA = 5.31 mAs = 0.00147 mAh
Total per cycle: 0.079 mAh
```

**Daily energy (288 cycles/day):**
```
288 × 0.079 mAh = 22.8 mAh/day
```

### 3.2 Alarm Mode (30-second cycle)

| Phase | Duration | Total Current |
|---|---|---|
| Active (6.2s) | 6.2s | 45mA avg |
| Sleep (23.8s) | 23.8s | 18µA |

**Energy per cycle:**
```
Active: 6.2s × 45mA = 279 mAs = 0.0775 mAh
Sleep: 23.8s × 18µA = 0.428 mAs = 0.000119 mAh
Total per cycle: 0.0776 mAh
```

**Daily energy (2880 cycles/day):**
```
2880 × 0.0776 mAh = 223.5 mAh/day
```

### 3.3 Always-On Current (Quiescent)

| Component | Current | Notes |
|---|---|---|
| AMS1117 quiescent | 5 mA | **CRITICAL: Always flows** |
| CN3065 quiescent | 0.3 mA | From battery |
| DW01A/FS8205A | 0.005 mA | Battery protection |
| **Total always-on** | **5.3 mA** | **127 mAh/day just from quiescent!** |

**⚠ CRITICAL ISSUE:** The AMS1117 quiescent current (5mA) is **greater than the entire sleep budget** (18µA). This makes deep sleep pointless — the system always draws 5.3mA from the battery.

---

## 4. Battery Life Analysis

### 4.1 Samsung INR18650-30Q Specifications

| Parameter | Value | Notes |
|---|---|---|
| Nominal capacity | 3000 mAh | At 0.2C discharge |
| Nominal voltage | 3.7V | Li-ion chemistry |
| Energy | 11.1 Wh | 3000mAh × 3.7V |
| Cycle life | 500 cycles | To 80% capacity |
| Charge voltage | 4.2V | CV termination |
| Discharge cutoff | 2.5V | Absolute minimum |
| Recommended cutoff | 3.0V | For longevity |

### 4.2 Scenario A: With AMS1117 (As-Designed)

**Problem:** AMS1117 dropout = 1.1V. Battery cannot discharge below 4.4V (3.3V + 1.1V).

**Effective capacity:** Only the top ~0.2V of the Li-ion curve (4.2V → 4.0V)
**Estimated capacity:** ~200 mAh (6.7% of total)

```
Battery life = 200 mAh / (5.3 mA quiescent + 22.8 mAh/day active)
            = 200 mAh / (127 mAh/day + 22.8 mAh/day)
            = 200 / 149.8
            = 1.3 days
```

**⚠ CRITICAL: With AMS1117, the system lasts ~1.3 days. This is NOT viable.**

### 4.3 Scenario B: With Switching Regulator (Recommended Fix)

**Solution:** Replace AMS1117 with a buck-boost converter (e.g., TPS61023, LTC3526) that can regulate from 2.5V to 4.2V.

**Effective capacity:** Full 3000mAh (discharge from 4.2V to 3.0V)

```
Battery life = 3000 mAh / (127 mAh/day + 22.8 mAh/day)
            = 3000 / 149.8
            = 20 days (no solar)
```

**With solar charging:**
```
Daily harvest = 5W × 5h sun × 0.7 efficiency / 3.7V = 4730 mAh/day @ 3.7V
Daily load = 149.8 mAh/day
Net surplus = 4730 - 149.8 = 4580 mAh/day
```

**With solar, battery never depletes** (massive surplus).

### 4.4 Scenario C: With AMS1117 + Higher Voltage Battery

**Alternative:** Use 2S Li-ion pack (7.4V nominal) to stay above AMS1117 dropout.

```
Battery life = 3000 mAh / 149.8 mAh/day = 20 days (no solar)
```

**But this changes the BOM** (2 cells in series, not 1).

---

## 5. Solar Charging Analysis

### 5.1 Solar Panel Specifications

| Parameter | Value | Notes |
|---|---|---|
| Rated power | 5W | At STC (1000W/m², 25°C) |
| Voltage (Vmp) | 5.5V | Maximum power point |
| Current (Imp) | 0.91A | At Vmp |
| Open-circuit voltage | 6.5V | VOC |
| Short-circuit current | 1.0A | ISC |

### 5.2 Daily Harvest Calculation

**Assumptions:**
- Location: Assam, India (26°N latitude)
- Monsoon season (Jun-Sep): 4-5 peak sun hours (PSH)
- Panel efficiency: 70% (dirt, temperature, angle)
- Charging efficiency: 80% (CN3065 losses)

```
Daily energy harvest = Panel power × PSH × panel_eff × charge_eff
                     = 5W × 4.5h × 0.7 × 0.8
                     = 12.6 Wh/day
```

**Convert to mAh at 3.7V:**
```
Daily harvest (mAh) = 12.6 Wh / 3.7V × 1000 = 3405 mAh/day
```

### 5.3 Energy Balance

| Metric | Value | Notes |
|---|---|---|
| Daily load (normal mode) | 149.8 mAh/day | With AMS1117 quiescent |
| Daily load (alarm mode) | 350.7 mAh/day | With AMS1117 quiescent |
| Daily harvest (monsoon) | 3405 mAh/day | With losses |
| **Surplus (normal)** | **3255 mAh/day** | Massive surplus |
| **Surplus (alarm)** | **3054 mAh/day** | Still massive surplus |

**Even with the AMS1117 quiescent problem, solar harvesting is abundant** — the issue is the regulator dropout, not the solar input.

### 5.4 Worst-Case Scenario (Cloudy Day)

```
PSH on very cloudy day = 1-1.5 hours
Daily harvest = 5W × 1.25h × 0.7 × 0.8 = 3.5 Wh = 946 mAh/day
Daily load = 149.8 mAh/day
Surplus = 946 - 149.8 = 796 mAh/day (still positive!)
```

**Even on the worst cloudy day, solar input exceeds load** — but only if the battery can actually be discharged (AMS1117 limitation).

---

## 6. Sleep-Mode Strategy

### 6.1 Recommended Sleep Sequence

```
┌─────────────────────────────────────────────────────────────────────┐
│                    SLEEP PREPARATION SEQUENCE                        │
├─────────────────────────────────────────────────────────────────────┤
│                                                                       │
│  1. Complete current TX/RX cycle                                     │
│  2. Command E22 to sleep:                                            │
│     - Set M0=HIGH, M1=HIGH (configuration mode)                     │
│     - Send AT+SLEEP command                                          │
│     - Or: Toggle M0/M1 to power-save mode                           │
│  3. Set VEXT LOW (GPIO 25) — powers off:                            │
│     - MPU6050                                                        │
│     - JSN-SR04T                                                      │
│     - Neo-6M GPS                                                     │
│  4. BMP280 stays on 3.3V rail (baro reference, 0.1µA sleep)         │
│  5. ESP32 enter deep sleep:                                          │
│     - Configure RTC timer wake                                       │
│     - Optional: GPIO wake on E22 AUX (for RX wake)                  │
│     - Call esp_deep_sleep_start()                                    │
│                                                                       │
│  On wake:                                                            │
│  1. ESP32 resets (cold boot)                                         │
│  2. Reload state from NVS                                            │
│  3. Set VEXT HIGH (GPIO 25)                                          │
│  4. Re-initialize E22 (AT commands)                                  │
│  5. Re-initialize sensors                                            │
│  6. Continue normal cycle                                            │
│                                                                       │
└─────────────────────────────────────────────────────────────────────┘
```

### 6.2 E22 Sleep Modes

| Mode | M0 | M1 | Current | Wake Method |
|---|---|---|---|---|
| Normal | 0 | 0 | 5-8 mA (RX) | N/A |
| Wake-up | 1 | 0 | 5-8 mA | Preamble detection |
| Power-save | 0 | 1 | 1-2 µA | WOR (wake on radio) |
| Configuration | 1 | 1 | 1-2 µA | AT commands |

**Recommended:** Use power-save mode (M0=0, M1=1) during ESP32 deep sleep.

### 6.3 VEXT Control Timing

```
VEXT Control Sequence:
  1. Set GPIO 25 HIGH → VEXT ON → Wait 10ms → Sensors ready
  2. Read sensors (BMP280, MPU6050, JSN-SR04T)
  3. Set GPIO 25 LOW → VEXT OFF → Sensors unpowered
  4. Enter deep sleep (VEXT stays OFF)

Wake Sequence:
  1. ESP32 wakes (RTC timer)
  2. Set GPIO 25 HIGH → VEXT ON → Wait 10ms → Sensors ready
  3. Read sensors
  4. Transmit telemetry
  5. Set GPIO 25 LOW → VEXT OFF
  6. Enter deep sleep
```

---

## 7. Critical Issues Summary

### 7.1 AMS1117 Dropout Problem (CRITICAL)

| Issue | Impact | Severity |
|---|---|---|
| AMS1117 dropout = 1.1V | Battery cannot discharge below 4.4V | **CRITICAL** |
| Effective capacity = 200 mAh | Battery life = 1.3 days | **CRITICAL** |
| Deep sleep meaningless | 5.3mA quiescent > 18µA sleep | **HIGH** |

**Recommended Fix:** Replace AMS1117 with buck-boost converter (TPS61023 or similar).

### 7.2 Battery Chemistry Mismatch (HIGH)

| Issue | Impact | Severity |
|---|---|---|
| Firmware LiFePO4 curve in `power_manager.cpp` | Incorrect % calculation | **HIGH** |
| CN3065 termination at 4.2V | Correct for Li-ion (matches BOM) | OK |
| Battery protection at 2.5V | Correct for Li-ion | OK |

**Fix:** Update `power_manager.cpp` voltage curve for Li-ion (4.2V full, 3.7V nom, 3.0V cutoff).

### 7.3 AMS1117 Efficiency (MEDIUM)

| Issue | Impact | Severity |
|---|---|---|
| Linear regulator efficiency | ~60-70% (wastes 30-40% as heat) | **MEDIUM** |
| Heat generation | May affect battery life | LOW |

**Fix:** Switching regulator (TPS61023) has 90%+ efficiency.

---

## 8. Recommended Modifications

### 8.1 Priority 1: Replace AMS1117 with Buck-Boost

| Component | Part | Cost | Impact |
|---|---|---|---|
| Buck-boost converter | TPS61023 | ~$2 | 90%+ efficiency, 2.5-5.5V input |
| Alternatives | LTC3526, MAX1724 | ~$2-3 | Similar performance |

**Benefit:** Full 3000mAh capacity accessible, 20+ day battery life without solar.

### 8.2 Priority 2: Update Firmware Power Curve

| File | Change | Effort |
|---|---|---|
| `power_manager.cpp` | Li-ion voltage curve | 1 hour |
| `config_manager.cpp` | Update defaults | 30 min |

### 8.3 Priority 3: Optimize E22 Sleep

| Action | Benefit | Effort |
|---|---|---|
| Use power-save mode (M0=0, M1=1) | 5-8mA → 1-2µA | Low |
| AT+SLEEP command | Automatic sleep | Low |

---

## 9. Power Budget Summary

### 9.1 As-Designed (With AMS1117)

| Metric | Value | Status |
|---|---|---|
| Battery capacity | 200 mAh (effective) | **CRITICAL** |
| Daily load (normal) | 149.8 mAh/day | Exceeds capacity |
| Daily load (alarm) | 350.7 mAh/day | Exceeds capacity |
| Battery life (no solar) | 1.3 days | **CRITICAL** |
| Battery life (with solar) | Indefinite (surplus) | OK (if charging works) |
| Sleep current | 5.3 mA (quiescent) | **HIGH** |

### 9.2 With Buck-Boost Fix (Recommended)

| Metric | Value | Status |
|---|---|---|
| Battery capacity | 3000 mAh (full) | OK |
| Daily load (normal) | 149.8 mAh/day | OK |
| Daily load (alarm) | 350.7 mAh/day | OK |
| Battery life (no solar) | 20 days | OK |
| Battery life (with solar) | Indefinite | OK |
| Sleep current | 18µA (actual) | OK |

---

## 10. Testing Recommendations

### 10.1 Bench Measurements (Before Deployment)

| Measurement | Target | Tool | Notes |
|---|---|---|---|
| ESP32 deep sleep current | < 20 µA | µA meter | Direct measurement |
| E22 sleep current | < 5 µA | µA meter | M0/M1 in power-save |
| BMP280 sleep current | < 1 µA | µA meter | In sleep mode |
| MPU6050 sleep current | < 10 µA | µA meter | In sleep mode |
| AMS1117 quiescent | ~5 mA | mA meter | Always flows |
| Total sleep current | < 6 mA | mA meter | **With AMS1117** |
| Total sleep current | < 50 µA | µA meter | **With buck-boost** |

### 10.2 Battery Discharge Curve

```
Procedure:
1. Charge battery to 4.2V
2. Disconnect solar panel
3. Log battery voltage every hour
4. Record time to reach 3.0V cutoff
5. Calculate actual capacity
```

### 10.3 Solar Charging Test

```
Procedure:
1. Discharge battery to 3.5V
2. Connect solar panel in sunlight
3. Log battery voltage every 10 minutes
4. Record time to reach 4.2V (full charge)
5. Calculate charging efficiency
```

---

**END OF POWER ANALYSIS**
