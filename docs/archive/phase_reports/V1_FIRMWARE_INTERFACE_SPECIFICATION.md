# V1 Firmware Interface Specification

**Date:** 2026-08-19
**Hardware Freeze:** V1.0 — FINAL
**Purpose:** Firmware-hardware interface definition for ESP32-WROOM-32 + peripherals

---

## 1. Hardware Abstraction Layer (HAL) Modules

### 1.1 Module Overview

| Module | File | Purpose | Interface |
|---|---|---|---|
| Power | `power_manager.h/cpp` | Battery monitoring, VEXT control, sleep | ADC, GPIO |
| GPS | `gps_manager.h/cpp` | NMEA parsing, position fix | UART2 |
| LoRa | `e22_driver.h/cpp` | E22-400T22S AT commands, transparent TX/RX | UART1 + GPIO |
| BMP280 | `drivers/bmp280.h/cpp` | Temperature + pressure | I2C |
| MPU6050 | `drivers/mpu6050.h/cpp` | Accelerometer + gyroscope | I2C |
| JSN-SR04T | `drivers/jsn_sr04t.h/cpp` | Ultrasonic distance | GPIO trigger/echo |
| Config | `config_manager.h/cpp` | NVS configuration storage | Flash |
| Telemetry | `telemetry_manager.h/cpp` | Data collection + transmission | All modules |
| Packet | `packet_manager.h/cpp` | Packet encode/decode | JSON |
| Security | `mesh_security.h/cpp` | ChaCha20 encrypt/decrypt | Software |
| Routing | `fadcr_router.h/cpp` | FADCR routing algorithm | Software |
| Link Adaptation | `link_adaptation.h` | SF/TX power selection | Software |

---

## 2. Data Structures

### 2.1 Sensor Packet Structure

```cpp
struct SensorData {
    float temperatureC;      // BMP280 temperature (°C)
    uint32_t baroPa;         // BMP280 pressure (Pa)
    float humidityPct;       // Always 0 (BMP280 has no humidity)
    float waterLevelMm;      // JSN-SR04T distance (mm)
    float tiltDeg;           // MPU6050 tilt angle (°)
    float accelX, accelY, accelZ;  // MPU6050 accelerometer (m/s²)
    float gyroX, gyroY, gyroZ;    // MPU6050 gyroscope (°/s)
};
```

### 2.2 Node Status Structure

```cpp
struct NodeStatus {
    char nodeId[8];          // e.g., "BB01"
    uint8_t batteryPct;      // Battery percentage (0-100)
    float batteryVoltageV;   // Battery voltage (V)
    bool isCharging;         // Solar charging active
    uint8_t faultFlags;      // FAULT_* bitmask
    uint32_t uptimeMs;       // Milliseconds since boot
    uint32_t txCount;        // Total packets transmitted
    uint32_t rxCount;        // Total packets received
};
```

### 2.3 Battery Structure

```cpp
struct BatteryInfo {
    float voltageV;          // Measured voltage (V)
    uint8_t percentage;      // Calculated percentage (0-100)
    bool isCharging;         // Solar panel providing charge
    uint8_t state;           // 0=NORMAL, 1=LOW, 2=CRITICAL, 3=BROWNOUT
};
```

### 2.4 GPS Structure

```cpp
struct GpsInfo {
    bool hasFix;             // Valid fix available
    double latitude;         // Decimal degrees
    double longitude;        // Decimal degrees
    float altitudeM;         // Altitude (meters)
    uint8_t satellites;      // Satellites in view
    uint32_t fixTimeMs;      // Time of last fix
};
```

### 2.5 LoRa Packet Structure

```cpp
struct MeshPacket {
    uint8_t seq;             // Sequence number
    char senderId[8];        // Source node ID
    char nextHopId[8];       // Next hop node ID
    uint8_t hops;            // Hop count
    bool isAdv;              // Advertisement packet
    uint8_t advCost;         // FADCR ETX cost
    bool isRetry;            // Retransmission flag
    uint32_t timestamp;      // Creation timestamp
    uint8_t payload[768];    // Encrypted payload
    uint8_t payloadLen;      // Payload length
};
```

---

## 3. Interface Definitions

### 3.1 Power Manager

```cpp
class PowerManager {
public:
    void begin();
    float readBatteryVoltage();     // Returns V (via ADC GPIO 36)
    uint8_t readBatteryPercent();   // Returns 0-100 (Li-ion curve)
    bool isCharging();              // Returns true if solar > battery
    void setVextOn();               // GPIO 25 HIGH → sensors ON
    void setVextOff();              // GPIO 25 LOW → sensors OFF
    void enterDeepSleep(uint32_t seconds);  // RTC timer wake
};
```

### 3.2 E22 Driver

```cpp
class E22Driver {
public:
    bool begin();                   // Initialize UART1, set normal mode
    bool sendConfig(const char* cmd);  // Send AT command (config mode)
    bool sendData(const uint8_t* data, size_t len);  // Transparent TX
    size_t receiveData(uint8_t* buffer, size_t maxLen);  // Transparent RX
    void setSleep();                // Enter power-save mode
    void setNormal();               // Enter normal mode
    bool isBusy();                  // Read AUX pin (GPIO 4)
};
```

### 3.3 BMP280 Driver

```cpp
class Bmp280Driver {
public:
    bool begin();                   // I2C init, chip ID verify
    float readTemperature();        // Returns °C
    uint32_t readPressure();        // Returns Pa
    void sleep();                   // Enter sleep mode
    void forcedMode();              // Single measurement
};
```

### 3.4 MPU6050 Driver

```cpp
class Mpu6050Driver {
public:
    bool begin();                   // I2C init, chip ID verify
    void readAccel(float &x, float &y, float &z);  // m/s²
    void readGyro(float &x, float &y, float &z);   // °/s
    float readTilt();               // Tilt angle (°)
    void sleep();                   // Enter sleep mode
};
```

### 3.5 JSN-SR04T Driver

```cpp
class JsnSr04tDriver {
public:
    void begin();                   // Set GPIO 5 output, GPIO 18 input
    float readDistanceMm();         // Returns distance (mm)
    bool isTimeout();               // True if no echo within 30ms
};
```

### 3.6 GPS Manager

```cpp
class GpsManager {
public:
    bool begin();                   // Initialize UART2
    bool update();                  // Parse NMEA, update fix
    GpsInfo getFix();               // Return current fix
    bool hasFix();                  // True if valid fix
};
```

---

## 4. State Machine

### 4.1 System States

```
┌─────────┐    ┌──────────────┐    ┌──────────────┐    ┌─────────┐
│  BOOT   │───▶│ INITIALIZATION│───▶│ NORMAL_OPS   │───▶│  SLEEP  │
│         │    │              │    │              │    │         │
└─────────┘    └──────────────┘    └──────┬───────┘    └────┬────┘
                                          │                  │
                                          ▼                  │
                                    ┌──────────────┐         │
                                    │    ALARM     │─────────┘
                                    │              │
                                    └──────────────┘
                                          │
                                          ▼
                                    ┌──────────────┐
                                    │    FAULT     │
                                    │              │
                                    └──────────────┘
```

### 4.2 State Descriptions

| State | Entry Condition | Actions | Exit Condition |
|---|---|---|---|
| BOOT | Power-on/reset | Hardware init, NVS load | All modules detected |
| INITIALIZATION | Boot complete | I2C scan, E22 config, sensor init | All init complete |
| NORMAL_OPS | Init complete | Read sensors, TX telemetry, sleep | Timer or fault |
| ALARM | Water > threshold | Faster TX (30s), continuous sensing | Water < threshold |
| SLEEP | Cycle complete | VEXT OFF, ESP32 deep sleep | RTC timer wake |
| FAULT | Critical error | Log fault, attempt recovery | Recovery or reset |

---

## 5. Timing Requirements

### 5.1 Sensor Polling

| Sensor | Poll Interval | Active Time | Notes |
|---|---|---|---|
| BMP280 | 5 min (normal), 30s (alarm) | ~40ms | Forced mode |
| MPU6050 | 5 min (normal), 30s (alarm) | ~40ms | Single read |
| JSN-SR04T | 5 min (normal), 30s (alarm) | ~40ms | Single trigger |
| GPS | 5 min (normal), 30s (alarm) | Continuous when powered | VEXT controlled |

### 5.2 LoRa Timing

| Operation | Duration | Notes |
|---|---|---|
| E22 wake from sleep | <100ms | M0/M1 mode switch |
| E22 TX (transparent) | ~100ms | 9600 baud, small packet |
| E22 RX window | 3s | Listening for ADV/telemetry |
| E22 sleep entry | <10ms | M0/M1 mode switch |

### 5.3 Sleep Cycle

| Phase | Duration | Power |
|---|---|---|
| Active (sensors + TX) | ~6.2s | 45mA avg |
| Sleep (VEXT OFF) | 294s | 18µA (with buck-boost) |
| Total cycle | 300s (5 min) | — |

---

## 6. Error Conditions

### 6.1 Fault Flags

| Flag | Bit | Cause | Recovery |
|---|---|---|---|
| FAULT_BMP280 | 0 | I2C timeout or wrong chip ID | Retry init, skip sensor |
| FAULT_MPU6050 | 1 | I2C timeout or wrong chip ID | Retry init, skip sensor |
| FAULT_JSN | 2 | Echo timeout (no target) | Retry measurement |
| FAULT_GPS | 3 | No fix after 5 min | Use last known position |
| FAULT_RADIO | 4 | E22 AT command fail | Reset E22, retry 3× |
| FAULT_BATTERY | 5 | Voltage < 3.0V | Reduce sampling |
| FAULT_BROWNOUT | 6 | V3V3 < 2.3V | Auto-reset |
| FAULT_SECURITY | 7 | Nonce wrap (65536 TXs) | Rekey or alert |

### 6.2 Recovery Actions

| Error | Detection | Recovery |
|---|---|---|
| I2C bus stuck | SCL/SDA low >1ms | Clock SCL 16×, reinit |
| E22 not responding | No "OK" after 1s | Power cycle E22, retry |
| GPS no fix | No valid NMEA after 5 min | Use last NVS position |
| Brownout | ESP32 internal BOR | Auto-reset from NVS |
| Nonce wrap | seq > 65535 | Log alert, continue (degraded security) |

---

**END OF FIRMWARE INTERFACE SPECIFICATION**
