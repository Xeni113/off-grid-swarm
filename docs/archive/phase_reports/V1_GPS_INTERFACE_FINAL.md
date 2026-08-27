# V1 GPS Interface Final

**Date:** 2026-08-19
**Module:** u-blox Neo-6M
**Status:** FINAL

---

## GPS Mode: Receive-Only (Primary) with Optional Full UART

The GPS is configured as **receive-only** for V1. NMEA sentences are received on GPIO 16 (UART2 RX). GPIO 17 is available for optional configuration but is not required for basic operation.

---

## Pin Assignment

| Signal | ESP32 Pin | Direction | Voltage | Notes |
|---|---|---|---|---|
| GPS_TX | GPIO 16 | GPS → ESP32 | 3.3V | NMEA sentences (UART2 RX) |
| GPS_RX | GPIO 17 | ESP32 → GPS | 3.3V | Config commands (optional) |
| GPS_VCC | VEXT | Power | 3.3V | Switched rail (OFF in sleep) |
| GPS_GND | GND | Ground | 0V | Common ground |

---

## Operation

### Receive-Only (V1 Default)

- GPS module transmits NMEA sentences at 9600 baud
- ESP32 receives on GPIO 16 (UART2 RX, default UART2 RX pin)
- No configuration required — module ships with sensible defaults
- Parse $GPGGA and $GPRMC for position fix

### Full UART (Optional)

- If GPS configuration is needed, use GPIO 17 (UART2 TX)
- Send u-blox UBX commands or NMEA configuration sentences
- Example: Change update rate, disable unused sentences
- **Not required for V1 prototype**

---

## NMEA Sentence Format

```
$GPGGA,hhmmss.ss,llll.ll,a,yyyyy.yy,a,x,xx,x.x,x.x,M,x.x,M,x.x,xxxx*hh
$GPRMC,hhmmss.ss,A,llll.ll,a,yyyyy.yy,a,x.x,x.x,ddmmyy,x.x,a*hh
```

---

## Firmware Integration

```cpp
// GPS receive-only mode
#define GPS_RX_PIN 16  // UART2 RX (default UART2 RX pin)
#define GPS_TX_PIN 17  // UART2 TX (optional config)

void gpsBegin() {
    Serial2.begin(9600, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
}

bool gpsReadNMEA(char* buffer, size_t maxLen) {
    if (Serial2.available()) {
        size_t len = Serial2.readBytesUntil('\n', buffer, maxLen - 1);
        buffer[len] = '\0';
        return len > 0;
    }
    return false;
}
```

---

**END OF GPS INTERFACE FINAL**
