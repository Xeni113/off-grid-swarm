# V1 Power Path Final

**Date:** 2026-08-19
**Status:** FINAL

---

## Power Flow

```
Solar Panel (5W, 6V)
    │
    ├──[SS14 Schottky]── CN3065 VIN+
    │                         │
    │                    CN3065 BAT+ ──── Battery (+)
    │                         │
    │                    DW01A/FS8205A ── VBAT rail (3.0-4.2V)
    │                         │
    │              ┌──────────┼──────────┐
    │              │                     │
    │         [AMS1117]            [ADC Divider]
    │              │                     │
    │         V3V3 rail              GPIO 36
    │         (3.3V)              (Battery ADC)
    │              │
    │    ┌─────────┼─────────┐
    │    │         │         │
    │ [ESP32]   [E22]    [N-MOSFET]
    │  3V3      VCC     Gate=GPIO25
    │                          │
    │                     VEXT rail
    │                     (3.3V switched)
    │                          │
    │              ┌───────────┼───────────┐
    │              │           │           │
    │          [BMP280]    [MPU6050]  [JSN-SR04T]
    │           VCC         VCC         VCC
    │
    └──[ADC Divider]── GPIO 39 (Solar ADC)
```

---

## Voltage Verification

| Rail | Nominal | Min | Max | Source | Consumers |
|---|---|---|---|---|---|
| VSOLAR | 5.5V | 0V | 6.5V (Voc) | Solar panel | CN3065 VIN+, ADC divider |
| VBAT | 3.7V | 3.0V | 4.2V | Li-ion cell | AMS1117, CN3065 BAT+, ADC divider |
| V3V3 | 3.3V | 3.3V | 3.3V | AMS1117 | ESP32, E22, BMP280, I2C pull-ups |
| VEXT | 3.3V | 0V | 3.3V | N-MOSFET drain | MPU6050, JSN-SR04T, GPS |

---

## Current Paths

| Path | Current | Notes |
|---|---|---|
| Solar → CN3065 → Battery | Up to 500mA | Charge current (PROG-set) |
| Battery → AMS1117 → V3V3 | Up to 200mA | ESP32 + E22 TX spikes |
| V3V3 → ESP32 | 20–50mA active | CPU + peripherals |
| V3V3 → E22 | 5–8mA RX, 120mA TX | LoRa radio |
| GPIO 25 → N-MOSFET → VEXT | Up to 50mA | Sensors (BMP280, MPU6050, JSN, GPS) |

---

## ADC Divider Verification

### Battery ADC (GPIO 36)

```
VBAT (3.0-4.2V) ──── 100kΩ ──┬── 100kΩ ──── GND
                               │
                            GPIO 36
                          (ADC1_CH0)

Divider ratio: 1:1
FSR: VBAT × 1.0 = 4.2V
At 3.7V: GPIO 36 sees 1.85V (safe for 3.3V ADC)
At 4.2V: GPIO 36 sees 2.10V (safe for 3.3V ADC)
```

### Solar ADC (GPIO 39)

```
VSOLAR (0-6V) ──── 200kΩ ──┬── 100kΩ ──── GND
                              │
                           GPIO 39
                         (ADC1_CH3)

Divider ratio: 2:1
FSR: VSOLAR × 0.5 × 3 = 9.9V (with ADC 11dB atten)
At 5.5V: GPIO 39 sees 1.83V (safe for 3.3V ADC)
At 6.5V: GPIO 39 sees 2.17V (safe for 3.3V ADC)
```

---

## Sensor Supply Compatibility

| Sensor | Supply Rail | Voltage | Min | Max | Compatible |
|---|---|---|---|---|---|
| BMP280 | V3V3 (always-on) | 3.3V | 1.71V | 3.6V | ✅ YES |
| MPU6050 | VEXT (switched) | 3.3V | 2.375V | 3.46V | ✅ YES |
| JSN-SR04T | VEXT (switched) | 3.3V | 3.3V | 5.5V | ✅ YES |
| Neo-6M | VEXT (switched) | 3.3V | 2.7V | 3.6V | ✅ YES |
| E22-400T22S | V3V3 (always-on) | 3.3V | 3.3V | 5.5V | ✅ YES |

---

## Known Limitation

**[PROTOTYPE-ONLY] AMS1117-3.3 Regulator:**
- Dropout voltage: 1.1V (typ @ 800mA), 0.6V (typ @ 50mA)
- Li-ion battery (4.2V max) cannot discharge below ~3.9V while maintaining 3.3V output
- Effective capacity: ~200–300 mAh (7–10% of 3000 mAh)
- **Runtime and battery-life measurements taken with this regulator are NOT representative of deployment conditions**
- **This regulator is for prototype bench testing only**
- Field deployment requires buck-boost converter (TPS61023) to extract full battery capacity
- Do not use AMS1117 power measurements to validate battery life or deployment viability

---

**END OF POWER PATH FINAL**
