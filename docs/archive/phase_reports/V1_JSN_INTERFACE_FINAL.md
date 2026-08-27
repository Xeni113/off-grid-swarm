# V1 JSN-SR04T Interface Final

**Date:** 2026-08-19
**Sensor:** JSN-SR04T-2.0 Waterproof Ultrasonic
**Status:** FINAL

---

## Logic Level Analysis

| Parameter | Value | Source |
|---|---|---|
| Operating voltage | 3.3V–5.5V | Datasheet |
| VCC (this design) | 3.3V (VEXT) | Frozen BOM |
| Echo HIGH output | ≥ 0.7 × VCC = ≥ 2.31V | Datasheet |
| Echo HIGH output (typical) | ≤ VCC = ≤ 3.3V | Typical behavior |
| ESP32 GPIO HIGH threshold | ≥ 0.75 × VDD = ≥ 2.48V | ESP32 datasheet |
| ESP32 GPIO max input | 3.6V (VDD + 0.3V) | ESP32 datasheet |

**Conclusion:** At 3.3V supply, JSN-SR04T echo output is ≤ 3.3V. ESP32 GPIO 18 can accept up to 3.6V. **No voltage divider or clamping is required.**

---

## Protection Recommendation

Although the echo voltage is within safe limits, adding a simple series resistor provides overcurrent protection in case of module fault:

```
JSN-SR04T ECHO ──── 1kΩ ──── GPIO 18
```

| Component | Value | Purpose |
|---|---|---|
| R_echo | 1kΩ ±5% | Current limiting (parasitic protection) |

This limits fault current to <3.3mA — well within ESP32 GPIO tolerance.

---

## Schematic Fragment

```
┌──────────────────┐         ┌──────────────────┐
│   JSN-SR04T-2.0  │         │   ESP32-WROOM-32 │
│                  │         │                  │
│ VCC  ────────────┼── VEXT  │                  │
│ GND  ────────────┼── GND   │                  │
│ TRIG ────────────┼─────────┼── GPIO 5         │
│ ECHO ────────────┼──[1kΩ]──┼── GPIO 18        │
│                  │         │                  │
└──────────────────┘         └──────────────────┘
```

---

## Pin Assignment

| Signal | ESP32 Pin | Direction | Voltage | Protection |
|---|---|---|---|---|
| JSN_TRIG | GPIO 5 | ESP32 → Sensor | 3.3V | None needed (output) |
| JSN_ECHO | GPIO 18 | Sensor → ESP32 | ≤3.3V | 1kΩ series resistor |
| JSN_VCC | VEXT | Power | 3.3V | Switched rail |
| JSN_GND | GND | Ground | 0V | Common ground |

---

## Timing

| Parameter | Value |
|---|---|
| Trigger pulse | 10µs HIGH |
| Echo timeout | 30ms (no target) |
| Measurement formula | distance_mm = echo_µs / 5.8 |
| Minimum distance | ~200mm |
| Maximum distance | ~4500mm |

---

**END OF JSN INTERFACE FINAL**
