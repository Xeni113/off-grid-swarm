# Firmware Architecture — Off-Grid Swarm V1 (Frozen Hardware)

**Date:** 2026-08-19
**Hardware Freeze Version:** V1.0
**Target:** ESP32-WROOM-32 + EBYTE E22-400T22S (433 MHz)

> **CRITICAL:** This document supersedes `docs/FIRMWARE_ARCHITECTURE.md` which targets ESP32-S3 + SX1262. The frozen hardware is fundamentally different — different MCU, different radio interface (UART vs SPI), different chemistry (Li-ion vs LiFePO4), different charger.

---

## 1. Folder Structure

```
firmware/
├── platformio.ini              # Build configuration (ESP32-WROOM-32 target)
├── include/
│   └── hal_interface.h         # GPIO/pin definitions (WROOM-32 mapping)
├── src/
│   ├── main.cpp                # Entry point, setup/loop, state machine
│   ├── config_manager.h/cpp    # NVS configuration storage
│   ├── e22_driver.h/cpp        # NEW: E22-400T22S UART LoRa driver
│   ├── e22_config.h            # NEW: AT command constants
│   ├── lora_manager.h/cpp      # REWRITTEN: Radio manager (uses e22_driver)
│   ├── fadcr_router.h/cpp      # FADCR routing (unchanged)
│   ├── packet_manager.h/cpp    # Packet codec (unchanged)
│   ├── mesh_security.h/cpp     # Security layer (unchanged)
│   ├── link_adaptation.h       # Link adaptation engine (unchanged)
│   ├── telemetry_manager.h/cpp # Telemetry pipeline (BMP280 humidity=0)
│   ├── sensor_manager.h/cpp    # Sensor drivers (BMP280, MPU6050)
│   ├── power_manager.h/cpp     # Power management (Li-ion curve)
│   ├── gps_manager.h/cpp       # GPS (Neo-6M, optional)
│   └── drivers/
│       ├── bmp280.h/cpp        # BMP280 driver (I2C 0x76)
│       ├── mpu6050.h/cpp       # MPU6050 driver (I2C 0x68)
│       └── jsn_sr04t.h/cpp     # JSN-SR04T driver (GPIO)
├── test/
│   ├── test_native.cpp         # Native unit tests
│   ├── run_native_msvc.bat     # Test runner (Windows)
│   └── mocks/
│       ├── Arduino.h           # Arduino mock
│       ├── Wire.h              # I2C mock
│       ├── E22.h               # NEW: E22 UART mock
│       ├── RadioLib.h          # DEPRECATED: kept for reference
│       └── Preferences.h       # NVS mock
└── build_native/               # Native build output
```

---

## 2. Module Structure

### 2.1 Module Dependency Graph

```
┌─────────────────────────────────────────────────────────────────────┐
│                        MODULE DEPENDENCY GRAPH                       │
├─────────────────────────────────────────────────────────────────────┤
│                                                                       │
│  ┌──────────────┐                                                      │
│  │  main.cpp    │                                                      │
│  │  (entry)     │                                                      │
│  └──────┬───────┘                                                      │
│         │                                                              │
│         ▼                                                              │
│  ┌──────────────┐    ┌──────────────┐    ┌──────────────┐            │
│  │ ConfigManager│◀───│ Telemetry    │◀───│ LoRaManager  │            │
│  │ (NVS)        │    │ Manager      │    │ (E22 driver) │            │
│  └──────────────┘    └──────┬───────┘    └──────┬───────┘            │
│                             │                    │                     │
│         ┌───────────────────┼───────────────────┘                     │
│         ▼                   ▼                                          │
│  ┌──────────────┐    ┌──────────────┐    ┌──────────────┐            │
│  │ SensorManager│    │ FadcrRouter  │    │ MeshSecurity │            │
│  │ (BMP280,     │    │ (routing)    │    │ (ChaCha20)   │            │
│  │  MPU6050)    │    └──────────────┘    └──────────────┘            │
│  └──────────────┘                                                      │
│         │                                                              │
│         ▼                                                              │
│  ┌──────────────┐    ┌──────────────┐    ┌──────────────┐            │
│  │ PowerManager │    │ GpsManager   │    │ E22Driver    │            │
│  │ (ADC, sleep) │    │ (Neo-6M)     │    │ (UART LoRa)  │            │
│  └──────────────┘    └──────────────┘    └──────────────┘            │
│                                                                       │
└─────────────────────────────────────────────────────────────────────┘
```

### 2.2 Module Responsibilities

| Module | Responsibility | Priority |
|---|---|---|
| `ConfigManager` | NVS configuration, node ID, radio params, thresholds | P0 |
| `LoRaManager` | Radio lifecycle, TX/RX, mesh packet handling | P0 |
| `E22Driver` | UART interface to E22-400T22S (AT commands, transparent mode) | P0 |
| `FadcrRouter` | FADCR routing, ETX, route selection, failover | P0 |
| `PacketManager` | Packet encoding/decoding, sequencing | P0 |
| `MeshSecurity` | ChaCha20 encryption, nonce construction, replay protection | P0 |
| `TelemetryManager` | Sensor → packet pipeline, payload construction | P1 |
| `SensorManager` | Sensor initialization, calibration, reading | P1 |
| `PowerManager` | ADC, battery %, VEXT control, sleep preparation | P1 |
| `GpsManager` | NMEA parsing, fix acquisition, coordinate reporting | P2 |
| `LinkAdaptation` | SF/TX power optimization (AT command interface) | P2 |

---

## 3. Driver Architecture

### 3.1 E22-400T22S UART Driver (NEW)

```cpp
// e22_driver.h — E22-400T22S UART LoRa Driver Interface

#ifndef E22_DRIVER_H
#define E22_DRIVER_H

#include <Arduino.h>
#include <HardwareSerial.h>

// E22 operating modes
enum E22Mode {
    E22_MODE_NORMAL = 0,      // M0=0, M1=0
    E22_MODE_WAKEUP = 1,      // M0=1, M1=0
    E22_MODE_POWERSAVE = 2,   // M0=0, M1=1
    E22_MODE_CONFIG = 3       // M0=1, M1=1
};

// E22 configuration parameters
struct E22Config {
    uint16_t address;         // Node address (0-65535)
    uint32_t frequency;       // Frequency in Hz (410-525 MHz)
    uint8_t spreadingFactor;  // 7-12 (LoRa SF)
    uint8_t bandwidth;        // 0=125kHz, 1=250kHz, 2=500kHz
    uint8_t codingRate;       // 1=4/5, 2=4/6, 3=4/7, 4=4/8
    uint8_t txPower;          // 2-22 dBm
    bool rssiEnable;          // Enable RSSI reporting
    bool fixedMode;           // Fixed transmission mode
};

class E22Driver {
public:
    E22Driver(HardwareSerial& serial, int m0Pin, int m1Pin, int auxPin);

    // Initialization
    bool begin(unsigned long baud = 9600);
    bool reset();

    // Configuration
    bool setMode(E22Mode mode);
    bool getConfig(E22Config& config);
    bool setConfig(const E22Config& config);
    bool setAddress(uint16_t address);
    bool setFrequency(uint32_t freqHz);
    bool setSpreadingFactor(uint8_t sf);
    bool setTxPower(uint8_t powerDbm);

    // Data transmission
    bool send(const uint8_t* data, size_t len);
    bool sendTo(uint16_t destAddress, const uint8_t* data, size_t len);
    bool receive(uint8_t* buffer, size_t& len, unsigned long timeoutMs = 1000);

    // Status
    bool isBusy();
    bool waitForReady(unsigned long timeoutMs = 1000);
    int getRssi();  // If RSSI reporting enabled

    // AT command interface
    bool sendAT(const char* cmd, char* response = nullptr, size_t respLen = 0, unsigned long timeoutMs = 1000);
    bool testConnection();

    // Low power
    bool enterSleep();
    bool exitSleep();

private:
    HardwareSerial& _serial;
    int _m0Pin, _m1Pin, _auxPin;
    E22Mode _currentMode;
    bool _initialized;

    void setModePins(E22Mode mode);
    bool waitAuxHigh(unsigned long timeoutMs);
    bool sendATRaw(const char* cmd, char* response, size_t respLen, unsigned long timeoutMs);
};

#endif // E22_DRIVER_H
```

### 3.2 Sensor Drivers

```cpp
// drivers/bmp280.h — BMP280 Driver Interface

#ifndef BMP280_H
#define BMP280_H

#include <Wire.h>

class BMP280Driver {
public:
    BMP280Driver(TwoWire& wire = Wire, uint8_t address = 0x76);

    bool begin();
    bool read(float& temperature, float& pressure);
    bool isConnected();

    // BMP280 has NO humidity sensor (unlike BME280)
    // Humidity will read 0 or NaN

private:
    TwoWire& _wire;
    uint8_t _address;
    bool _initialized;

    bool readRegister(uint8_t reg, uint8_t* data, size_t len);
    bool writeRegister(uint8_t reg, uint8_t value);
};

#endif // BMP280_H
```

```cpp
// drivers/mpu6050.h — MPU6050 Driver Interface

#ifndef MPU6050_H
#define MPU6050_H

#include <Wire.h>

struct MPU6050Data {
    float accelX, accelY, accelZ;  // m/s²
    float gyroX, gyroY, gyroZ;    // °/s
    float temperature;             // °C
    float tiltAngle;               // degrees from vertical
};

class MPU6050Driver {
public:
    MPU6050Driver(TwoWire& wire = Wire, uint8_t address = 0x68);

    bool begin();
    bool read(MPU6050Data& data);
    bool isConnected();
    float calculateTilt(const MPU6050Data& data);

private:
    TwoWire& _wire;
    uint8_t _address;
    bool _initialized;

    bool readRegister(uint8_t reg, uint8_t* data, size_t len);
    bool writeRegister(uint8_t reg, uint8_t value);
};

#endif // MPU6050_H
```

```cpp
// drivers/jsn_sr04t.h — JSN-SR04T Ultrasonic Driver Interface

#ifndef JSN_SR04T_H
#define JSN_SR04T_H

#include <Arduino.h>

class JSNSR04TDriver {
public:
    JSNSR04TDriver(int trigPin, int echoPin);

    bool begin();
    bool readDistanceMm(int& distanceMm);
    bool readDistanceCm(float& distanceCm);

    // Timeout for echo (adjustable based on max range)
    void setTimeout(unsigned long timeoutUs = 30000);  // 30ms = ~5m

private:
    int _trigPin, _echoPin;
    unsigned long _timeoutUs;
    bool _initialized;
};

#endif // JSN_SR04T_H
```

---

## 4. Task Scheduling Architecture

### 4.1 Main Loop State Machine

```
┌─────────────────────────────────────────────────────────────────────┐
│                    MAIN LOOP STATE MACHINE                           │
├─────────────────────────────────────────────────────────────────────┤
│                                                                       │
│  ┌──────────┐    ┌──────────┐    ┌──────────┐    ┌──────────┐      │
│  │  BOOT    │───▶│  SENSE   │───▶│   TX     │───▶│   SLEEP  │      │
│  │          │    │          │    │          │    │          │      │
│  │ Init     │    │ Read     │    │ Send     │    │ Deep     │      │
│  │ radios   │    │ sensors  │    │ telemetry│    │ sleep    │      │
│  │ config   │    │ encode   │    │ forward  │    │ until    │      │
│  │          │    │ packets  │    │ packets  │    │ next     │      │
│  └──────────┘    └──────────┘    └──────────┘    │ cycle    │      │
│       │                                           └────┬─────┘      │
│       │                                                │            │
│       │         ┌──────────────────────────────────────┘            │
│       │         │                                                   │
│       │         ▼                                                   │
│       │    ┌──────────┐                                             │
│       │    │  RX      │◀────────────────────────────────────────┐   │
│       │    │  WINDOW  │                                         │   │
│       │    │          │    ┌──────────┐    ┌──────────┐         │   │
│       │    │ Listen   │───▶│ PROCESS  │───▶│ FORWARD  │─────────┘   │
│       │    │ for      │    │ packets  │    │ packets  │             │
│       │    │ incoming │    │          │    │          │             │
│       │    └──────────┘    └──────────┘    └──────────┘             │
│       │                                                              │
│       │    ┌──────────┐                                             │
│       └───▶│ ALARM    │◀──── Flood threshold exceeded              │
│            │ MODE     │                                             │
│            │          │    (30s TX interval, not 5min)              │
│            └──────────┘                                             │
│                                                                       │
└─────────────────────────────────────────────────────────────────────┘
```

### 4.2 Timing Diagram (Normal Mode)

```
Time (s)    0     5     10    15    20    ...   295   300   305
            │     │     │     │     │           │     │     │
            ▼     ▼     ▼     ▼     ▼           ▼     ▼     ▼
            ┌─────┐                                         ┌─────┐
BOOT        │BOOT │                                         │BOOT │
            └──┬──┘                                         └──┬──┘
               │                                              │
            ┌──▼──┐                                         ┌──▼──┐
SENSE       │SENSE│                                         │SENSE│
            └──┬──┘                                         └──┬──┘
               │                                              │
            ┌──▼──┐                                         ┌──▼──┐
TX          │ TX  │                                         │ TX  │
            └──┬──┘                                         └──┬──┘
               │                                              │
            ┌──▼──┐                                         ┌──▼──┐
RX WINDOW   │ RX  │  (3 second listen)                     │ RX  │
            └──┬──┘                                         └──┬──┘
               │                                              │
            ┌──▼──────────────────────────────────────────────▼──┐
SLEEP       │                  DEEP SLEEP                        │
            │                  (295 seconds)                      │
            └────────────────────────────────────────────────────┘
```

### 4.3 Timing Diagram (Alarm Mode)

```
Time (s)    0     30    60    90    120   150   ...   290   300
            │     │     │     │     │     │           │     │
            ▼     ▼     ▼     ▼     ▼     ▼           ▼     ▼
            ┌─────┐                                         ┌─────┐
BOOT        │BOOT │                                         │BOOT │
            └──┬──┘                                         └──┬──┘
               │                                              │
            ┌──▼──┐                                         ┌──▼──┐
SENSE       │SENSE│                                         │SENSE│
            └──┬──┘                                         └──┬──┘
               │                                              │
            ┌──▼──┐  ┌────┐  ┌────┐  ┌────┐  ┌────┐        ┌──▼──┐
TX          │ TX  │  │ TX │  │ TX │  │ TX │  │ TX │  ...   │ TX  │
            └──┬──┘  └─┬──┘  └─┬──┘  └─┬──┘  └─┬──┘        └──┬──┘
               │       │       │       │       │               │
            ┌──▼──┐  ┌─▼──┐  ┌─▼──┐  ┌─▼──┐  ┌─▼──┐        ┌──▼──┐
RX WINDOW   │ RX  │  │ RX │  │ RX │  │ RX │  │ RX │  ...   │ RX  │
            └──┬──┘  └─┬──┘  └─┬──┘  └─┬──┘  └─┬──┘        └──┬──┘
               │       │       │       │       │               │
            ┌──▼──┐  ┌─▼──┐  ┌─▼──┐  ┌─▼──┐  ┌─▼──┐        ┌──▼──┐
SLEEP       │ 27s │  │ 27s│  │ 27s│  │ 27s│  │ 27s│  ...   │ 27s │
            └─────┘  └────┘  └────┘  └────┘  └────┘        └─────┘
```

---

## 5. Data Flow Architecture

### 5.1 Sensor → Telemetry → Packet → Radio

```
┌─────────────────────────────────────────────────────────────────────┐
│                      DATA FLOW PIPELINE                              │
├─────────────────────────────────────────────────────────────────────┤
│                                                                       │
│  ┌──────────┐    ┌──────────┐    ┌──────────┐    ┌──────────┐      │
│  │  BMP280  │───▶│          │    │          │    │          │      │
│  │ (baro)   │    │          │    │          │    │          │      │
│  └──────────┘    │          │    │          │    │          │      │
│  ┌──────────┐    │ Sensor   │    │ Telemetry│    │ Packet   │      │
│  │ MPU6050  │───▶│ Manager  │───▶│ Manager  │───▶│ Manager  │───▶ RADIO
│  │ (tilt)   │    │          │    │          │    │          │      │
│  └──────────┘    │          │    │          │    │          │      │
│  ┌──────────┐    │          │    │          │    │          │      │
│  │JSN-SR04T │───▶│          │    │          │    │          │      │
│  │ (water)  │    │          │    │          │    │          │      │
│  └──────────┘    │          │    │          │    │          │      │
│  ┌──────────┐    │          │    │          │    │          │      │
│  │ GPS      │───▶│          │    │          │    │          │      │
│  │ (coords) │    │          │    │          │    │          │      │
│  └──────────┘    └──────────┘    └──────────┘    └──────────┘      │
│                                                                       │
│  ┌──────────┐    ┌──────────┐    ┌──────────┐    ┌──────────┐      │
│  │ Power    │───▶│          │    │          │    │          │      │
│  │ Manager  │    │          │    │          │    │          │      │
│  │ (battery)│    │          │    │          │    │          │      │
│  └──────────┘    └──────────┘    └──────────┘    └──────────┘      │
│                                                                       │
└─────────────────────────────────────────────────────────────────────┘
```

### 5.2 Packet Structure (Unchanged)

```cpp
// MeshPacket structure (packet_manager.h)
struct MeshPacket {
    String sender;        // Node ID (e.g., "BB01")
    String nextHop;       // Next hop node ID
    uint16_t seq;         // Sequence number
    uint8_t hops;         // Hop count
    bool isAdv;           // Is this an advertisement?
    uint8_t advCost;      // Advertising cost (for FADCR)
    bool isRetry;         // Is this a retry?
    uint32_t ct;          // Created timestamp
    String payload;       // Telemetry data (JSON)
};
```

### 5.3 Telemetry Payload Structure (Updated for BMP280)

```json
{
  "sender": "BB01",
  "seq": 123,
  "hops": 0,
  "waterLevelMm": 1500,
  "stageMm": 1500,
  "temperatureC": 28.5,
  "humidityPct": 0,
  "baroPa": 101325,
  "tiltDeg": 2.3,
  "batteryPct": 85,
  "batteryMv": 3850,
  "solarMv": 5200,
  "faults": 0,
  "timestamp": 1692000000
}
```

**Note:** `humidityPct` is always 0 (BMP280 has no humidity sensor).

### 5.4 Routing Flow (FADCR)

```
┌─────────────────────────────────────────────────────────────────────┐
│                      FADCR ROUTING FLOW                              │
├─────────────────────────────────────────────────────────────────────┤
│                                                                       │
│  INCOMING PACKET                                                      │
│       │                                                              │
│       ▼                                                              │
│  ┌──────────────┐                                                   │
│  │ Deduplicate  │ (check seen cache, drop if duplicate)              │
│  └──────┬───────┘                                                   │
│         │                                                            │
│         ▼                                                            │
│  ┌──────────────┐                                                   │
│  │ Validate     │ (check hop count < max, packet structure valid)    │
│  └──────┬───────┘                                                   │
│         │                                                            │
│         ▼                                                            │
│  ┌──────────────┐                                                   │
│  │ Update       │ (learn reverse route, update ETX)                  │
│  │ Route Table  │                                                   │
│  └──────┬───────┘                                                   │
│         │                                                            │
│         ▼                                                            │
│  ┌──────────────┐                                                   │
│  │ Is Gateway?  │── YES ──▶ Extract telemetry, deliver to serial     │
│  └──────┬───────┘                                                   │
│         │ NO                                                         │
│         ▼                                                            │
│  ┌──────────────┐                                                   │
│  │ Select Next  │ (FADCR: best learned route, or flood fallback)     │
│  │ Hop          │                                                   │
│  └──────┬───────┘                                                   │
│         │                                                            │
│         ▼                                                            │
│  ┌──────────────┐                                                   │
│  │ Forward      │ (increment hops, set nextHop, transmit)            │
│  │ Packet       │                                                   │
│  └──────────────┘                                                   │
│                                                                       │
└─────────────────────────────────────────────────────────────────────┘
```

### 5.5 Power Management Flow

```
┌─────────────────────────────────────────────────────────────────────┐
│                    POWER MANAGEMENT FLOW                             │
├─────────────────────────────────────────────────────────────────────┤
│                                                                       │
│  ┌──────────────┐                                                   │
│  │ Read Battery │ (ADC GPIO 36, 1:1 divider)                        │
│  │ Voltage      │                                                   │
│  └──────┬───────┘                                                   │
│         │                                                            │
│         ▼                                                            │
│  ┌──────────────┐                                                   │
│  │ Calculate    │ (Li-ion curve: 4.2V=100%, 3.7V=50%, 3.0V=0%)      │
│  │ Percentage   │                                                   │
│  └──────┬───────┘                                                   │
│         │                                                            │
│         ▼                                                            │
│  ┌──────────────┐                                                   │
│  │ Check State  │                                                   │
│  │ Thresholds   │                                                   │
│  └──────┬───────┘                                                   │
│         │                                                            │
│    ┌────┼────┬────────┐                                              │
│    │    │    │        │                                              │
│    ▼    ▼    ▼        ▼                                              │
│  NORMAL LOW CRIT BROWN                                               │
│  (all) (20%) (10%) (<5%)                                             │
│    │    │    │        │                                              │
│    │    │    │    ┌───▼───┐                                          │
│    │    │    └───▶│ SLEEP │ (no TX, no radio)                       │
│    │    │         └───────┘                                          │
│    │    │                                                            │
│    │    ▼                                                            │
│    │  ┌──────────┐                                                   │
│    └─▶│  SENSE   │ (reduced sampling)                                │
│       │  + TX    │                                                   │
│       └──────────┘                                                   │
│                                                                       │
└─────────────────────────────────────────────────────────────────────┘
```

---

## 6. Build Configuration

### 6.1 platformio.ini (Updated for WROOM-32)

```ini
[platformio]
default_envs = esp32dev

[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
build_flags = 
    -D TARGET_ESP32
    -D ARDUINO_USB_CDC_ON_BOOT=1
    -std=gnu++17
build_unflags = 
    -std=gnu++11
lib_deps = 
    bblanchon/ArduinoJson@^7.0.4
    adafruit/Adafruit MPU6050@^2.2.6
    adafruit/Adafruit Unified Sensor@^1.1.14
    # NOTE: RadioLib NOT used (E22 uses UART, not SPI)

[env:native]
platform = native
build_flags = 
    -D TARGET_NATIVE
    -std=c++17
    -I test/mocks
lib_deps = 
    bblanchon/ArduinoJson@^7.0.4
lib_compat_mode = off
```

### 6.2 Build Flags

| Flag | Value | Purpose |
|---|---|---|
| `TARGET_ESP32` | Defined | ESP32-specific code paths |
| `TARGET_NATIVE` | Defined (native) | Mock driver code paths |
| `ARDUINO_USB_CDC_ON_BOOT=1` | 1 | Enable USB serial on boot |
| `std=gnu++17` | C++17 | Modern C++ features |

### 6.3 Memory Budget

| Region | ESP32-WROOM-32 | Budget | Used (est.) |
|---|---|---|---|
| Flash | 4 MB | 2 MB app | ~800 KB |
| SRAM | 520 KB | 200 KB heap | ~120 KB |
| PSRAM | None | — | — |
| NVS | 20 KB | Config storage | ~2 KB |

---

## 7. Error Handling Architecture

### 7.1 Fault Classification

| Fault | Severity | Recovery |
|---|---|---|
| I2C bus timeout | HIGH | Power-cycle VEXT, retry once |
| BMP280 not found | MEDIUM | Log fault, continue (no baro) |
| MPU6050 not found | MEDIUM | Log fault, continue (no tilt) |
| JSN-SR04T timeout | MEDIUM | Log fault, use last value |
| E22 not responding | HIGH | Reset module, retry 3x |
| E22 AT command fail | HIGH | Reset module, retry 3x |
| GPS no fix | LOW | Log fault, use last position |
| Battery low | HIGH | Enter sleep mode |
| Battery critical | CRITICAL | Emergency sleep (no TX) |

### 7.2 Watchdog Strategy

```cpp
// Watchdog implementation (ESP32 WDT)
void enableWatchdog() {
    esp_task_wdt_init(10, true);  // 10 second timeout
    esp_task_wdt_add(NULL);       // Add current task
}

void feedWatchdog() {
    esp_task_wdt_reset();
}
```

**Watchdog feeding points:**
- After sensor read cycle
- After TX completion
- After RX window
- After E22 command completion
- After NVS write

### 7.3 Error Propagation

```
Sensor Error → Telemetry Fault Flags → Packet Payload → Gateway Alert
      │
      ▼
  VEXT Power Cycle (retry)
      │
      ▼
  3 Retries → FAULT sensor → Continue with degraded data
```

---

## 8. Configuration Storage (NVS Keys)

| Key | Type | Default | Description |
|---|---|---|---|
| `nodeId` | String | "BB00" | Node identifier |
| `freq` | Float | 433.0 | LoRa frequency (MHz) |
| `sf` | Int | 12 | Spreading factor |
| `txPower` | Int | 22 | TX power (dBm) |
| `txInterval` | UInt32 | 300000 | TX interval (ms) |
| `alarmInterval` | UInt32 | 30000 | Alarm TX interval (ms) |
| `floodThreshold` | UInt32 | 200 | Flood threshold (mm) |
| `securityKey` | Blob | 0x00... | 32-byte ChaCha20 key |
| `netId` | UInt32 | 0x4F475352 | Network identifier |
| `lastSeq` | UInt32 | 0 | Last sequence number |
| `batteryCalib` | Float | 1.0 | ADC calibration factor |

---

## 9. Migration Checklist (Existing Code → Frozen Hardware)

### 9.1 Must-Change

| File | Change | Effort |
|---|---|---|
| `platformio.ini` | Board target `esp32dev` | Small |
| `hal_interface.h` | Complete pin reassignment | Medium |
| `lora_manager.h/cpp` | Rewrite for UART (E22) | **Large** |
| `power_manager.cpp` | Li-ion voltage curve | Medium |
| `config_manager.cpp` | Update defaults (433 MHz) | Small |
| `sensor_manager.cpp` | BMP280 address (0x76) | Small |
| `telemetry_manager.cpp` | Humidity=0 handling | Small |

### 9.2 Must-Create

| File | Purpose | Effort |
|---|---|---|
| `e22_driver.h/cpp` | E22 UART driver | **Large** |
| `e22_config.h` | AT command constants | Small |
| `test/mocks/E22.h` | E22 mock for testing | Medium |

### 9.3 No-Change

| File | Reason |
|---|---|
| `fadcr_router.h/cpp` | Platform-independent |
| `packet_manager.h/cpp` | Platform-independent |
| `mesh_security.h/cpp` | Platform-independent |
| `link_adaptation.h` | Platform-independent |
| `simulation/*.py` | Platform-independent |

---

## 10. Testing Strategy

### 10.1 Unit Tests (Native)

- E22 driver AT command parsing
- Packet encode/decode
- Security nonce construction
- FADCR route selection
- Power percentage calculation (Li-ion curve)
- BMP280 register read (mock I2C)

### 10.2 Integration Tests (ESP32)

- Sensor read cycle (BMP280 + MPU6050 + JSN-SR04T)
- E22 configuration (AT commands)
- E22 transparent mode (TX/RX)
- FADCR routing (3-node chain)
- Deep sleep wake cycle
- VEXT power switching

### 10.3 Field Tests

- Single node → gateway communication
- Multi-hop routing (3+ nodes)
- Alarm mode activation
- Low-battery behavior
- 24-hour endurance test

---

**END OF FIRMWARE ARCHITECTURE**
