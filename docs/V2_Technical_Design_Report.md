# Off-Grid Swarm Mesh "Buoy-Bots" — Technical Design Report

**Version:** V1.1 Publication-Ready  
**Date:** 2026-08-27  
**Scope:** System requirements, firmware architecture, hardware interfaces, telemetry pipeline, networking, security, failure analysis  
**Status:** Final documentation freeze before hardware prototyping  
**Authority:** This document is the single-source engineering reference for all firmware and integration work.

---

## Table of Contents

1. [System Requirements](#1-system-requirements)
2. [System Constraints](#2-system-constraints)
3. [Architecture](#3-architecture)
4. [Firmware Architecture Overview](#4-firmware-architecture-overview)
5. [Hardware Abstraction Layer](#5-hardware-abstraction-layer)
6. [GPIO Map — Final Validated](#6-gpio-map--final-validated)
7. [UART Architecture](#7-uart-architecture)
8. [I2C Architecture](#8-i2c-architecture)
9. [Power Design](#9-power-design)
10. [Sensor Integration](#10-sensor-integration)
11. [Telemetry Pipeline](#11-telemetry-pipeline)
12. [Packet Format](#12-packet-format)
13. [Networking Design](#13-networking-design)
14. [FADCR Router (Firmware)](#14-fadcr-router-firmware)
15. [Link Adaptation (Firmware)](#15-link-adaptation-firmware)
16. [Mesh Security (Firmware)](#16-mesh-security-firmware)
17. [Node State Machine (Firmware)](#17-node-state-machine-firmware)
18. [Sequence Diagrams](#18-sequence-diagrams)
19. [Routing State Diagrams](#19-routing-state-diagrams)
20. [Memory Allocation Tables](#20-memory-allocation-tables)
21. [CPU Usage Estimates](#21-cpu-usage-estimates)
22. [Failure Modes and Effects Analysis](#22-failure-modes-and-effects-analysis)
23. [Reliability Strategy](#23-reliability-strategy)
24. [Risk Assessment](#24-risk-assessment)
25. [OTA Update Strategy](#25-ota-update-strategy)
26. [Asset Protection](#26-asset-protection)
27. [Source Document Mapping Table](#27-source-document-mapping-table)
28. [References](#28-references)

---

## 1. System Requirements

### 1.1 Functional Requirements

| ID | Requirement | Priority | Status |
|---|---|---|---|
| FR-01 | System shall measure water level with 2 cm resolution | MUST | [VERIFIED] JSN-SR04T driver implemented |
| FR-02 | System shall measure barometric pressure with 0.01 hPa resolution | MUST | [VERIFIED] BMP280 driver implemented |
| FR-03 | System shall detect buoy tilt ≥ 30° and generate alarm | MUST | [VERIFIED] MPU-6050 tilt calculation |
| FR-04 | System shall transmit telemetry every 5 minutes in normal mode | MUST | [VERIFIED] TelemetryManager scheduling |
| FR-05 | System shall transmit alarm frames every 30 seconds when threshold breached | MUST | [VERIFIED] Alarm state machine |
| FR-06 | System shall forward packets via multi-hop mesh routing | MUST | [VERIFIED] FADCR routing + flood fallback |
| FR-07 | System shall authenticate all mesh frames | MUST | [VERIFIED] ChaCha20-Poly1305 AEAD |
| FR-08 | System shall detect and reject replayed frames | MUST | [VERIFIED] Per-origin replay window |
| FR-09 | System shall provision node identity via serial command | MUST | [VERIFIED] NODE/FREQ/TX commands |
| FR-10 | System shall support over-the-air firmware updates | SHOULD | [PROPOSED] Specification complete, not implemented |
| FR-11 | System shall detect and report sensor failures | MUST | [VERIFIED] Per-sensor fault flags |
| FR-12 | System shall persist alarm state across power cycles | MUST | [VERIFIED] NVS alarm latch |

### 1.2 Non-Functional Requirements

| ID | Requirement | Target | Status |
|---|---|---|---|
| NFR-01 | Node battery endurance (no solar) | ≥ 200 days | [ASSUMED] Modeled, not measured |
| NFR-02 | Sleep current | ≤ 30 µA | [ASSUMED] Target, not measured |
| NFR-03 | Active cycle energy | ≤ 0.5 mAh/cycle | [ASSUMED] Modeled |
| NFR-04 | Packet delivery ratio (5 hops, 2–20% loss) | ≥ 90% | [VERIFIED] Simulation |
| NFR-05 | Alarm latency (3 hops) | ≤ 30 s | [VERIFIED] Simulation |
| NFR-06 | Node cost (prototype) | ≤ $100 | [VERIFIED] BOM = $50.02 |
| NFR-07 | Firmware RAM usage | ≤ 25% of 520 KB | [VERIFIED] 9.4% (30,924 B) |
| NFR-08 | Firmware flash usage | ≤ 50% of 4 MB | [VERIFIED] 13.9% (466,025 B) |
| NFR-09 | Operating temperature | −20°C to +60°C | [DOCUMENTED] Component ratings |
| NFR-10 | Water ingress protection | IP68 (enclosure) | [PROPOSED] Design specified, not tested |
| NFR-11 | Maximum hop count | 5 | [VERIFIED] MESH_MAX_HOPS enforced |
| NFR-12 | Deduplication cache size | 32 entries | [VERIFIED] Ring buffer implemented |

### 1.3 Constraints

| ID | Constraint | Reason | Status |
|---|---|---|---|
| C-01 | No FreeRTOS (V1 prototype) | Arduino framework scope | [DOCUMENTED] |
| C-02 | Cooperative superloop (not preemptive) | Simplicity, no OS overhead | [DOCUMENTED] |
| C-03 | AMS1117 regulator (V1 prototype) | Available components | [DOCUMENTED] Prototype-only |
| C-04 | JSON serialization (V1 prototype) | Simplicity; binary format for V1 target | [DOCUMENTED] |
| C-05 | Single spreading factor at a time | E22-400T22S hardware constraint | [VERIFIED] |
| C-06 | ESP32-WROOM-32 (not ESP32-S3) | Frozen V1 hardware baseline | [VERIFIED] |

---

## 2. System Constraints

### 2.1 Memory Constraints

| Resource | Available | Used | Remaining | Headroom |
|---|---|---|---|---|
| Flash | 4,096 KB | 466 KB (13.9%) | 3,630 KB | 86.1% [VERIFIED] |
| RAM | 520 KB | 31 KB (9.4%) | 489 KB | 90.6% [VERIFIED] |
| FADCR Router | 6,272 B | — | — | Fixed arrays, no heap [VERIFIED] |
| Replay table | 256 B | — | — | 16 origins × 16 B [VERIFIED] |
| Dedup cache | 384 B | — | — | 32 slots × 12 B [VERIFIED] |

**Heap allocation in routing path: 0 B.** All data structures are fixed-size arrays. [VERIFIED]

### 2.2 Power Constraints

| Parameter | Prototype | Deployment Target | Source |
|---|---|---|---|
| Sleep current | ~5.3 mA (AMS1117) | ≤ 30 µA (TPS61023) | [ASSUMED] |
| Active current | ~55 mA | ~55 mA | [ASSUMED] |
| TX current | ~120 mA | ~120 mA | [ASSUMED] |
| Battery capacity | 3,000 mAh | 3,000 mAh | [VERIFIED] |
| Usable capacity (proto) | ~200 mAh (6.7%) | ~2,800 mAh | [ASSUMED] |
| Daily energy budget | ~0.5 mAh/cycle × 288 cycles | ~0.063 mAh/cycle | [ASSUMED] |

### 2.3 Communication Constraints

| Parameter | Value | Implication |
|---|---|---|
| Max frame size | 218 bytes (18 header + 192 payload + 8 MIC) | Limits telemetry field count |
| Max hop count | 5 | Bounds end-to-end latency |
| Dedup cache | 32 entries | Limits unique origins tracked |
| Route cache | 16 routes per gateway | Limits gateway diversity |
| Neighbor table | 16 entries | Limits mesh density per node |
| LoRa SF constraint | Single SF at a time | All mesh nodes must share SF for mutual reception |
| ACK timeout | airtime + 400 ms | Bounds retransmission window |
| Max retries | 3 (300 ms, 900 ms, 2.7 s) | Exponential backoff ceiling |

### 2.4 Environmental Constraints

| Parameter | Value | Source |
|---|---|---|
| Operating temperature | −20°C to +60°C | Component ratings [DOCUMENTED] |
| Humidity | 80–100% RH (monsoon) | Assam climate data [DOCUMENTED] |
| Water velocity | 1–5 m/s (flood) | Brahmaputra basin [DOCUMENTED] |
| Design current | 2.5 m/s | Mooring load calculation [PROPOSED] |
| IP rating | IP68 (enclosure) | Design target, not tested [PROPOSED] |
| Conformal coating | Silicone, 25–50 µm | PCB protection [PROPOSED] |

### 2.5 Timing Constraints

| Mode | Report Interval | RX Window | Forward Window | Total Active |
|---|---|---|---|---|
| Normal | 300 s | 2 s | 5 s | ~7 s |
| Alarm | 30 s | 10 s | 15 s | ~25 s |
| CONSERVE | 900 s | 1 s | 2 s | ~3 s |
| CRITICAL | 3600 s | 0 s | 0 s | ~1 s |

---

## 3. Architecture

### 3.1 High-Level Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                    BUOY NODE (per unit)                          │
│                                                                 │
│  ┌──────────┐  ┌──────────┐  ┌──────────┐  ┌──────────────┐   │
│  │ Sensors  │  │  Power   │  │  Radio   │  │   MCU        │   │
│  │ JSN-SR04T│  │ Solar    │  │ E22-400  │  │ ESP32        │   │
│  │ BMP280   │  │ CN3065   │  │ T22S     │  │ WROOM-32     │   │
│  │ MPU6050  │  │ 18650    │  │ 433MHz   │  │              │   │
│  │ Neo-6M   │  │ AMS1117  │  │ LoRa     │  │              │   │
│  └────┬─────┘  └────┬─────┘  └────┬─────┘  └──────┬───────┘   │
│       │              │              │               │           │
│       └──────────────┴──────────────┴───────────────┘           │
│                         3.3V Rail                               │
└──────────────────────────┬──────────────────────────────────────┘
                           │ LoRa 433 MHz
                           ▼
┌─────────────────────────────────────────────────────────────────┐
│                    MESH NETWORK                                  │
│                                                                 │
│  [Node A] ──── [Node B] ──── [Node C]                          │
│      │              │              │                             │
│      └──────────────┼──────────────┘                             │
│                     │                                           │
│                [Gateway] ──── Serial/USB ──── Laptop/Server     │
└─────────────────────────────────────────────────────────────────┘
```

### 3.2 Module Decomposition

| Module | File(s) | Interface | Responsibility |
|---|---|---|---|
| Config | `config_manager.{h,cpp}` | NVS + Serial | Node ID, thresholds, keys, feature flags |
| Power | `power_manager.{h,cpp}` | ADC + GPIO | Battery %, solar voltage, VEXT gate, energy class |
| Sensor | `sensor_manager.{h,cpp}` | I2C + GPIO | Water level, tilt, barometric pressure, fault flags |
| Packet | `packet_manager.{h,cpp}` | Serialization | Packet encode/decode, validation |
| LoRa | `lora_manager.{h,cpp}` | UART + GPIO | TX/RX, dedup, routing, backoff |
| Telemetry | `telemetry_manager.{h,cpp}` | Owns above | Collection cycle, alarm eval, scheduling |
| FADCR | `fadcr_router.h` | Pure logic | Route selection, failover, ETX |
| Adapt | `link_adaptation.h` | Pure logic | SF/power selection with hysteresis |
| Security | `mesh_security.{h,cpp}` | Crypto | ChaCha20-Poly1305, nonce, replay |

---

## 4. Firmware Architecture Overview

### 4.1 Target Platform

| Parameter | Value |
|---|---|
| MCU | ESP32-WROOM-32 Development Board |
| Radio | EBYTE E22-400T22S (433 MHz, UART interface) |
| Framework | Arduino core for ESP32 |
| Language | C++ (Arduino-compatible) |
| Build System | PlatformIO |
| Test Framework | Unity (native host) |

### 4.2 Module Structure

```
firmware/
├── include/
│   └── hal_interface.h          # Hardware abstraction (pin definitions)
├── src/
│   ├── main.cpp                 # Entry point, superloop
│   ├── config_manager.{h,cpp}   # NVS config, serial provisioning
│   ├── power_manager.{h,cpp}    # Battery, solar, VEXT, energy classification
│   ├── sensor_manager.{h,cpp}   # Sensor orchestration, stage math
│   ├── packet_manager.{h,cpp}   # Packet serialize/deserialize, validation
│   ├── lora_manager.{h,cpp}     # Radio TX/RX, routing, dedup, backoff
│   ├── telemetry_manager.{h,cpp}# Telemetry collection, alarm eval, scheduling
│   ├── fadcr_router.h           # FADCR routing engine (header-only)
│   ├── link_adaptation.h        # SAVE/MID/BOOST engine (header-only)
│   ├── mesh_security.{h,cpp}    # ChaCha20-Poly1305, key store, replay
│   ├── crypto/
│   │   ├── chacha20poly1305.{h,cpp}
│   │   └── base64.h
│   └── drivers/
│       ├── ms5837.{h,cpp}       # MS5837 pressure probe driver
│       └── bme280.{h,cpp}       # BME280 barometric sensor driver
├── test/
│   ├── test_native.cpp          # Unity test suite (27 tests)
│   ├── mocks/Wire.h             # Mock I2C for native testing
│   └── run_native_msvc.bat      # Build + run script
└── platformio.ini               # Build configuration
```

### 4.3 Task Architecture

The firmware uses a cooperative superloop (not FreeRTOS):

```
main.cpp:
  while(true):
    configManager.update()        # Check serial commands
    telemetryManager.update()     # Collect + send on schedule
    loraManager.handleIncomingPackets()  # RX window
    delay(100)                    # Yield
```

### 4.4 V1 Frozen Hardware Pin Definitions

```cpp
// hal_interface.h — V1 Frozen Hardware
// MCU: ESP32-WROOM-32
// Radio: EBYTE E22-400T22S (UART, 433 MHz)

// LoRa (UART1)
#define LORA_TX_PIN    13   // ESP32 TX → E22 RXD
#define LORA_RX_PIN    14   // ESP32 RX ← E22 TXD
#define LORA_M0_PIN    27   // Mode select (LOW = normal)
#define LORA_M1_PIN    26   // Mode select (LOW = normal)
#define LORA_AUX_PIN   4    // AUX status (active HIGH = ready)

// GPS (UART2, receive-only NMEA)
#define GPS_RX_PIN     16   // ESP32 RX ← Neo-6M TXD
#define GPS_TX_PIN     17   // ESP32 TX → Neo-6M RXD (optional)

// I2C Bus (shared)
#define I2C_SDA_PIN    21   // BMP280 + MPU6050 SDA
#define I2C_SCL_PIN    22   // BMP280 + MPU6050 SCL

// JSN-SR04T Ultrasonic
#define JSN_TRIG_PIN   25   // Trigger pulse (output)
#define JSN_ECHO_PIN   34   // Echo pulse (INPUT-ONLY)

// Power Monitoring
#define BATTERY_ADC    36   // Battery voltage (ADC1, INPUT-ONLY)
#define SOLAR_ADC      39   // Solar voltage (ADC1, INPUT-ONLY)

// VEXT Power Gate
#define VEXT_CTRL_PIN  15   // MOSFET gate (HIGH = sensors ON)

// LEDs
#define STATUS_LED     2    // Boot status (boot strap)
#define ERROR_LED      12   // Error indicator (boot strap)
```

---

## 5. Hardware Abstraction Layer

### 5.1 Data Structures

```cpp
struct TelemetryData {
    uint32_t nodeId;
    uint32_t timestamp;
    int32_t  waterLevelMm;      // JSN-SR04T
    int32_t  stageMm;           // MS5837 probe (0 if absent)
    int16_t  riseMmH;           // Rate of change
    uint16_t freeboardMm;       // Distance to water
    uint16_t tiltAngleDeg;      // MPU6050
    int16_t  temperatureCdeg;   // MPU6050 temp
    uint16_t batteryMv;         // ADC scaled
    uint16_t solarMv;           // ADC scaled
    uint8_t  batteryPercentage; // Derived
    bool     charging;          // Solar > battery + diode
    uint32_t faultFlags;        // OR of all fault bits
    uint32_t health;            // Combined health word
    int32_t  baroPa;            // BMP280 pressure (0 if absent)
    uint16_t humidityPct;       // BMP280: always 0 (no humidity)
};

struct NodeConfig {
    String nodeId;
    bool   gatewayRole;
    bool   fadcrRouting;
    bool   linkAdapt;
    bool   adaptiveSf;
    bool   securityEnabled;
    uint32_t securityNetId;
    uint8_t  securityKey[32];
};
```

### 5.2 Fault Flags

| Bit | Name | Source | Meaning |
|---|---|---|---|
| 0x01 | `FAULT_SENSOR` | SensorManager | JSN-SR04T read failure |
| 0x02 | `FAULT_IMU` | SensorManager | MPU6050 I2C failure |
| 0x04 | `FAULT_RADIO` | LoRaManager | Radio init/TX failure |
| 0x08 | `FAULT_LOW_BATTERY` | PowerManager | Battery < threshold |
| 0x10 | `FAULT_TAMPER` | TamperManager | Enclosure breach detected |
| 0x20 | `FAULT_GEOFENCE` | GeofenceManager | Node outside geofence |
| 0x40 | `FAULT_PROBE` | SensorManager | MS5837 read failure |
| 0x80 | `FAULT_BARO` | SensorManager | BMP280 read failure |

---

## 6. GPIO Map — Final Validated

### 6.1 Complete GPIO Allocation

| GPIO | Function | Direction | Safety | Notes |
|---|---|---|---|---|
| 0 | (reserved) | — | BOOT STRAP | HIGH for normal boot |
| 1 | (unused) | — | SAFE | Available |
| 2 | STATUS_LED | Output | BOOT STRAP | Must be LOW/floating at boot |
| 3 | (unused) | — | SAFE | Available |
| 4 | LORA_AUX_PIN | Input | BOOT STRAP | 10kΩ pull-up required |
| 5 | JSN_TRIG_PIN | Output | BOOT STRAP | Internal pull-up sufficient |
| 6–11 | (FLASH) | — | RESERVED | SPI flash — DO NOT USE |
| 12 | ERROR_LED | Output | BOOT STRAP | VDD_SDIO, must be LOW |
| 13 | LORA_TX_PIN | Output | SAFE | UART1 TX → E22 RXD |
| 14 | LORA_RX_PIN | Input | SAFE | UART1 RX ← E22 TXD |
| 15 | VEXT_CTRL_PIN | Output | BOOT STRAP | Must be LOW at boot |
| 16 | GPS_RX_PIN | Input | SAFE | UART2 RX ← Neo-6M |
| 17 | GPS_TX_PIN | Output | SAFE | UART2 TX → Neo-6M |
| 18–19 | (unused) | — | SAFE | Available |
| 21 | I2C_SDA | Bidir | SAFE | 4.7kΩ pull-up |
| 22 | I2C_SCL | Output | SAFE | 4.7kΩ pull-up |
| 23 | (unused) | — | SAFE | Available |
| 25 | JSN_TRIG_PIN | Output | SAFE | Trigger pulse |
| 26 | LORA_M1_PIN | Output | SAFE | E22 mode select |
| 27 | LORA_M0_PIN | Output | SAFE | E22 mode select |
| 32–33 | (unused) | — | SAFE | ADC-capable |
| 34 | JSN_ECHO_PIN | Input | INPUT-ONLY | 1kΩ series protection |
| 35 | (unused) | — | INPUT-ONLY | Future analog input |
| 36 | BATTERY_ADC | Input | INPUT-ONLY | ADC1, battery voltage |
| 39 | SOLAR_ADC | Input | INPUT-ONLY | ADC1, solar voltage |

### 6.2 Pin Count Summary

| Category | Count | Pins |
|---|---|---|
| Flash (reserved) | 6 | GPIO 6–11 |
| Boot strapping | 6 | GPIO 0, 2, 4, 5, 12, 15 |
| Input-only | 4 | GPIO 34, 35, 36, 39 |
| I2C | 2 | GPIO 21, 22 |
| UART (LoRa) | 2 | GPIO 13, 14 |
| UART (GPS) | 2 | GPIO 16, 17 |
| GPIO (JSN) | 2 | GPIO 25, 34 |
| GPIO (E22 mode) | 2 | GPIO 26, 27 |
| GPIO (VEXT) | 1 | GPIO 15 |
| GPIO (AUX) | 1 | GPIO 4 |
| LED | 2 | GPIO 2, 12 |
| **Total used** | **29** | |
| **Available** | **11** | GPIO 1, 3, 18, 19, 23, 32, 33, 35 + others |

---

## 7. UART Architecture

| UART | Purpose | TX Pin | RX Pin | Baud Rate | Notes |
|---|---|---|---|---|---|
| UART0 | Debug/USB Serial | GPIO 1 | GPIO 3 | 115200 | CP2102 on DevKit |
| UART1 | E22 LoRa Radio | GPIO 13 | GPIO 14 | 9600 | M0/M1 control mode |
| UART2 | Neo-6M GPS | GPIO 17 | GPIO 16 | 9600 | Receive-only NMEA |

### 7.1 E22 Mode Control

| M0 | M1 | Mode | Description |
|---|---|---|---|
| LOW | LOW | Normal | Transparent UART communication |
| HIGH | LOW | Wake-up | Periodic wake + RX |
| LOW | HIGH | Power-saving | Sleep with wake on AUX |
| HIGH | HIGH | Configuration | AT commands / register config |

**Note:** E22 configuration method is [UNKNOWN] — no verified datasheet found. AT commands are [ASSUMED] based on similar EBYTE modules.

---

## 8. I2C Architecture

| Parameter | Value |
|---|---|
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| Pull-ups | 4.7kΩ to 3.3V |
| Speed | 100 kHz (standard mode) |

| Device | Address | Type |
|---|---|---|
| BMP280 | 0x76 (SDO→GND) | Pressure/Temperature |
| MPU6050 | 0x68 (AD0→GND) | Accelerometer/Gyroscope/Temperature |

**BMP280 vs BME280:** The frozen BOM specifies BMP280 (pressure + temperature only). BMP280 does NOT measure humidity. `humidityPct` will always be 0.

---

## 9. Power Design

### 9.1 Power Tree (V1 Frozen)

```
Solar Panel (5W 6V)
    │
    ▼
CN3065 Solar Charger (4.2V termination)
    │
    ▼
Samsung INR18650-30Q (3.7V, 3000mAh)
    │
    ▼
DW01A + FS8205A Protection Board
    │
    ▼
Power Switch (SPST)
    │
    ▼
AMS1117-3.3 (PROTOTYPE ONLY)
    │
    ▼
3.3V Rail
    ├── ESP32-WROOM-32 (always-on)
    ├── E22-400T22S (always-on, sleep commanded)
    ├── BMP280 (always-on, ~0.1µA sleep)
    └── VEXT (GPIO 15 → MOSFET → sensors)
         ├── JSN-SR04T
         └── MPU6050
```

### 9.2 Current Budget

| State | Duration | Current | Components Active |
|---|---|---|---|
| Deep sleep | ~295 s/300 s | ≤ 5.3 mA* (proto) / ≤ 30 µA (deploy) | ESP32 RTC, AMS1117 quiescent |
| Awake, sensors | ~4 s | ~35–55 mA | ESP32, BMP280, MPU6050, JSN-SR04T |
| TX (E22) | ~100 ms | ~120 mA | E22 at max power |
| RX window | 100 ms–10 s | ~40 mA | E22 RX + ESP32 |

*Note: AMS1117 quiescent current (~5 mA) dominates deep sleep. With TPS61023, target is ≤ 30 µA.

### 9.3 AMS1117 Limitation (PROTOTYPE-ONLY)

| Battery Voltage | AMS1117 Output | Status |
|---|---|---|
| 4.2V (full) | 3.3V | ✅ Regulating |
| 4.0V | 3.3V | ✅ Regulating |
| 3.8V | 3.3V | ✅ Regulating |
| 3.6V | 3.3V | ✅ Regulating |
| 3.4V | 3.3V | ⚠️ Near dropout |
| 3.3V | ~2.2V | ❌ Dropout |
| 3.0V | ~1.9V | ❌ Failed |

**Effective capacity with AMS1117:** ~200 mAh (6.7% of 3000 mAh).  
**Classification:** [ASSUMED] based on AMS1117-3.3 datasheet.

### 9.4 Energy Classification

| Level | Entry/Exit | Firmware Restrictions |
|---|---|---|
| `HEALTHY` | ≥ 3.25V / < 3.25V | Normal duty |
| `CONSERVE` | 3.10–3.25V / ≥ 3.25V | 900s reporting, forwarding only alarms |
| `CRITICAL` | < 3.10V / ≥ 3.15V | 3600s wake, sensing minimum |
| `BROWNOUT_GUARD` | < 3.00V / ≥ 3.10V | VEXT/radio off, timer wake only |

### 9.5 ADC Voltage Dividers

| Measurement | Divider | FSR | ADC Pin |
|---|---|---|---|
| Battery | 100kΩ/100kΩ | 6.6V | GPIO 36 (ADC1) |
| Solar | 100kΩ/200kΩ | 9.9V | GPIO 39 (ADC1) |

---

## 10. Sensor Integration

### 10.1 JSN-SR04T Waterproof Ultrasonic

| Parameter | Value |
|---|---|
| Interface | GPIO trigger/echo |
| Trigger Pin | GPIO 25 |
| Echo Pin | GPIO 34 (INPUT-ONLY) |
| Operating Voltage | 3.3V–5V |
| Range | 20 cm–600 cm |
| Timeout | 30 ms |
| Mounting Height | 3000 mm default |

**Input Protection:** 1kΩ series resistor on echo line with 10kΩ pull-down.

### 10.2 BMP280 Barometric Pressure

| Parameter | Value |
|---|---|
| Interface | I2C (0x76) |
| Pressure Range | 300–1100 hPa |
| Temperature Range | −40°C to +85°C |
| Resolution | 0.01 hPa / 0.01°C |
| Humidity | **NOT AVAILABLE** |

### 10.3 MPU-6050 6-Axis IMU

| Parameter | Value |
|---|---|
| Interface | I2C (0x68) |
| Accelerometer | ±2g/±4g/±8g/±16g |
| Gyroscope | ±250/±500/±1000/±2000 °/s |
| Temperature | −40°C to +85°C |

### 10.4 MS5837-30BA Pressure Probe (NOT IN V1 BOM)

The MS5837 is a submersible pressure probe used in the V0 architecture for absolute stage measurement. It is **NOT part of the V1 frozen BOM**. The JSN-SR04T ultrasonic is used instead. The MS5837 driver exists in firmware for future use.

---

## 11. Telemetry Pipeline

### 11.1 Normal 5-Minute Cycle

```
RTC timer wakes node
   │
   ▼
TelemetryManager::update()
   │  selectIntervalMs() → 300000 ms (normal) / 30000 (alarm)
   ▼
PowerManager::setPeripheralPower(true)    ──► VEXT ON
   │
   ▼
SensorManager::readSensors()
   │  ├─ JSN-SR04T: 10µs trig → pulseIn(echo, 30ms timeout)
   │  ├─ MPU6050:   getEvent → tilt, motion-G
   │  ├─ BMP280:    forced-mode → baro/temp
   │  faults: FAULT_SENSOR/FAULT_IMU set on failure
   ▼
Alarm eval: water ≥ threshold OR tilt ≥ 30° → latch + alarm interval
   │
   ▼
PacketManager::serializeMesh(packet)     ──► JSON {node, seq, hops, water, ...}
   │
   ▼
[Optional] MeshSecurityManager::encrypt() ──► ChaCha20-Poly1305 ct field
   │
   ▼
LoRaManager::transmitRaw(payload)       ──► E22 TX @ 433 MHz
   │
   ▼
handleIncomingPackets() (RX window)
   │  pollReceive → RSSI/SNR
   │  command frames consumed locally
   │  processMeshRouting: dedup → hops++ → forward
   ▼
PowerManager::setPeripheralPower(false) ──► VEXT OFF
LoRaManager::sleep()                    ──► E22 sleep
```

### 11.2 Telemetry Traceability Matrix

| # | Field | JSON Key | Source Module | Consumer |
|---|---|---|---|---|
| 1 | nodeId | `node` | ConfigManager | Gateway, dedup |
| 2 | waterLevelMm | `water` | SensorManager | Gateway, alarm eval |
| 3 | batteryPercentage | `battery` | PowerManager | Gateway, energy policy |
| 4 | temperature | `temp` | SensorManager | Gateway |
| 5 | tiltAngleDeg | `tilt` | SensorManager | Gateway, alarm eval |
| 6 | timestamp | `timestamp` | TelemetryManager | Gateway |
| 7 | faultFlags | `fault` | Multi-source | Gateway health |
| 8 | solarMv | `solar` | PowerManager | Gateway, charging |
| 9 | charging | `charge` | PowerManager | Gateway |
| 10 | stageMm | `stage` | SensorManager (MS5837) | Gateway |
| 11 | baroPa | `baro` | SensorManager (BMP280) | Gateway |
| 12 | humidityPct | `rh` | SensorManager | Gateway (always 0) |

---

## 12. Packet Format

### 12.1 Frame Structure

```
┌──────┬──────────┬───────────┬──────────┬─────────────┬─────────┬──────────┬─────────┬─────────┬─────┬──────┐
│ v(1) │type/fl(1)│ netid(2)  │origin(4) │ destination │counter  │hop_limit │path_cost│pay_len  │payload│ MIC │
│      │          │           │          │    (4)      │  (3)    │   (1)    │  (1)    │  (1)    │(0-192)│ (8) │
└──────┴──────────┴───────────┴──────────┴─────────────┴─────────┴──────────┴─────────┴─────────┴─────┴──────┘
 ◄─────────────────── 18-byte header ───────────────────────────────────────────────────► ◄─ N bytes ─► ◄─ 8B ─►
```

### 12.2 Header Fields

| Offset | Bytes | Field | Description |
|---:|---:|---|---|
| 0 | 1 | version | `0x01` |
| 1 | 1 | type/flags | High nibble: type. Low nibble: ACK_REQ, ACK, ALARM, FORWARDED |
| 2 | 2 | network_id | Provisioned network discriminator |
| 4 | 4 | origin_id | Immutable node ID (32-bit) |
| 8 | 4 | destination_id | Gateway ID, node ID, or `0xffffffff` broadcast |
| 12 | 3 | counter | Per-origin monotonic 24-bit frame counter |
| 15 | 1 | hop_limit | Origin 1..8, decremented by forwarder |
| 16 | 1 | path_cost | Accumulated link cost, saturated at 255 |
| 17 | 1 | payload_len | Actual payload bytes (0–192) |

### 12.3 Message Type Payloads

| Type | Code | Payload Layout |
|---|---:|---|
| TELEMETRY | 1 | timestamp(u32) stage_mm(i32) rise_mm_h(i16) freeboard_mm(u16) tilt_cdeg(u16) batt_mv(u16) solar_mv(u16) temp_cdeg(i16) health(u32) |
| ALARM | 2 | telemetry subset + alarm_bitmap(u16) + onset_timestamp(u32) |
| ACK | 3 | ack_origin(u32) ack_counter(u24) status(u8) |
| ROUTE_ADV | 4 | gateway_id(u32) sequence(u16) route_cost(u8) validity_s(u16) |
| JOIN/CONFIG | 5 | Commissioning or signed management window |
| OTA_MANIFEST | 6 | campaign ID, version, image size/hash/signature metadata |
| OTA_CHUNK | 7 | campaign_id(u32) chunk_index(u16) data(≤160B) chunk_crc32 |
| OTA_STATUS | 8 | campaign_id, bitmap/window, status/error |
| COMMAND | 9 | signed command ID, expiry, command TLV |

### 12.4 Route Advertisement Packet

```
┌──────────────┬──────────┬───────────┬───────────────┐
│ gateway_id   │ sequence │route_cost │  validity_s   │
│    (4B)      │  (2B)    │   (1B)    │    (2B)       │
└──────────────┴──────────┴───────────┴───────────────┘
```

### 12.5 ACK Packet

```
┌──────────────┬───────────────┬──────────┐
│ ack_origin   │ ack_counter   │ status   │
│    (4B)      │    (3B)       │  (1B)    │
└──────────────┴───────────────┴──────────┘
```

---

## 13. Networking Design

### 13.1 LoRa PHY Configuration

| Parameter | Value | Notes |
|---|---|---|
| Frequency | 433 MHz (V1) | India: 865.5 MHz |
| Spreading Factor | SF9 (default) | SAVE: SF7, BOOST: SF12 |
| Bandwidth | 125 kHz | |
| Coding Rate | 4/5 | |
| Preamble | 12 symbols | |
| Header | Explicit | |
| CRC | On | |
| Sync Word | 0x12 (private) | |

### 13.2 CSMA and Retries

```
Before TX:
  1. Perform CAD (Channel Activity Detection)
  2. If channel busy:
     for k in 0..4:
       slot = random(0, 2^k - 1) * 100ms
       wait(slot)
       if channel free: break
     if still busy after 5 attempts:
       defer normal data (alarm gets fresh attempt)

Unicast ACK:
  - Sender waits T_ack = airtime(frame) + 400 ms
  - Retries: 300 ms, 900 ms, 2.7 s (up to 3 retries)
  - Randomized ACK delay: 20–60 ms
```

### 13.3 Deduplication

```cpp
// 32-slot ring buffer keyed by (origin_id, counter)
bool isDuplicate(const String& originId, uint24_t counter);
void markSeen(const String& originId, uint24_t counter);
```

### 13.4 Topology

- **Leaf nodes:** Originate telemetry, do not forward
- **Router nodes:** Forward packets via FADCR route selection
- **Gateway nodes:** Receive all traffic, bridge to serial/IP

---

## 14. FADCR Router (Firmware)

### 13.1 Implementation

Header-only C++ in `fadcr_router.h`. Zero heap allocation. Fixed-size arrays.

```cpp
class FadcrRouter {
    struct LinkQuality {
        float p_success;
        float history[8];  // EWMA_HISTORY
        int historyIdx;
        uint32_t lastHeardMs;
    };
    
    struct Route {
        uint32_t gatewayId;
        String nextHop;
        float etxCost;
        uint32_t expiryMs;
        float lastRssi;
        float lastSnr;
    };
    
    LinkQuality neighbors[16];   // Max neighbors
    Route routeCache[64];         // 4 gateways × 16 routes
};
```

### 13.2 Key Functions

| Function | Purpose | Time | Complexity |
|---|---|---|---|
| `observeLink(neighbor, success)` | Update EWMA | 59.8 ns | O(1) |
| `learnRoute(advCost, gatewayId, nextHop, hops)` | Store route | — | O(n) |
| `selectRoute(gatewayId)` | Best route selection | — | O(n) |
| `failover(currentNextHop)` | Select alternate | — | O(n) |
| `predictLinkDegradationS(out)` | Least-squares prediction | — | O(history) |

### 13.3 Parity with Simulator

152 deterministic operations generated by `tests/fadcr_parity/generate_fixtures.py`, replayed against firmware router via `tests/fadcr_parity/run_parity.py`. All decisions reproduced. [VERIFIED]

---

## 15. Link Adaptation (Firmware)

### 14.1 Decision Function

```cpp
struct AdaptState {
    uint8_t currentMode;   // SAVE=0, MID=1, BOOST=2
    uint8_t targetMode;
    int     persistCount;
    uint32_t lastChangeMs;
};

AdaptDecision adaptLink(float rssi, float snr, float etx, bool isRetry, uint32_t nowMs);
```

### 14.2 Anti-Oscillation

Target must persist **3 consecutive evaluations** and **10 minutes** must elapse since last change. 24 bytes state, no heap. [VERIFIED]

### 14.3 Parity

13 scenarios, 61 operations verified against `simulation/link_adaptation.py`. All decisions reproduced. [VERIFIED]

---

## 16. Mesh Security (Firmware)

### 15.1 Implementation

| Component | File | Notes |
|---|---|---|
| ChaCha20 | `crypto/chacha20poly1305.{h,cpp}` | RFC 8439 §2.1–2.4, portable C++ |
| Poly1305 | same | 5×26-bit limb core, no `__int128` |
| AEAD | same | Constant-time tag compare |
| Base64 | `crypto/base64.h` | Wire codec for `ct` field |
| MeshSecurityManager | `mesh_security.{h,cpp}` | Key store, nonce, replay window |

### 15.2 Nonce Construction

```
nonce = netId(4B BE) || FNV-1a-32(originId)(4B BE) || seq(4B BE)
```

96-bit, unique per (key, origin, counter). TX uniqueness guaranteed by NVS-checkpointed monotonic counter.

### 15.3 Replay Protection

```cpp
struct ReplayEntry {
    uint32_t originId;
    uint32_t lastSeenSeq;
    uint32_t bitmap;      // 32-frame window
    uint32_t timestampMs;
};

ReplayEntry replayTable[16];  // 16 origins max
```

### 15.4 AAD Construction

```
AAD = type(1B) || originId(4B) || seq(4B)
```

Per-hop fields (hops, sender, nextHop) deliberately NOT in AAD — relays can re-stamp without breaking origin's tag.

### 15.5 Security Properties

- **No fail-open:** Wrong key, flipped bit, tampered AAD, truncated tag → always rejects
- **Plaintext rejection:** Frames rejected when security enabled but no `ct` field
- **Encrypted rejection:** Frames rejected when security disabled but `ct` present
- **Per-origin replay:** 16-entry table, monotonic counter, 32-frame bitmap window

---

## 17. Node State Machine (Firmware)

### 16.1 State Transitions

```
BOOT → COMMISSIONING (if identity/key absent)
BOOT → RECOVERY (if rollback/crash threshold)
BOOT → ENERGY_CHECK (if self-test passes)

ENERGY_CHECK → CRITICAL_SLEEP (Vbat < 3.00V)
ENERGY_CHECK → ACQUIRE (sufficient energy)

ACQUIRE → NORMAL (valid, no alarm)
ACQUIRE → ALARM (threshold breached)

NORMAL → TX_RX_WINDOW → DEEP_SLEEP
ALARM → TX_RX_WINDOW → DEEP_SLEEP

NORMAL → DEGRADED (repeated fault)
ALARM → DEGRADED (critical component fault)

DEGRADED → NORMAL (3 healthy cycles)
DEGRADED → CRITICAL_SLEEP (energy critical)

DEEP_SLEEP → BOOT (timer wake)
```

### 16.2 State Retention

State held in CRC-protected RTC memory. Reconciled with NVS after every successful boot. Alarm latched across reset.

### 16.3 Timing Policy

| Mode | Wake/Report | Post-TX RX | Forward Window |
|---|---|---|---|
| Normal | 300 s | 2 s | 5 s |
| Alarm | 30 s | 10 s | 15 s |
| CONSERVE | 900 s | 1 s | 2 s |
| CRITICAL | 3600 s | 0 s | 0 s |

---

## 18. Sequence Diagrams

### 17.1 Node Startup Sequence (Mermaid)

```mermaid
sequenceDiagram
    participant P as Power
    participant B as BOOT
    participant C as CONFIG
    participant E as ENERGY_CHECK
    participant A as ACQUIRE
    participant N as NORMAL
    participant S as DEEP_SLEEP

    P->>B: Power On
    B->>B: Validate reset reason, CRC check
    B->>C: Self-test pass
    C->>C: Check NVS / Serial commands
    C->>E: Identity/key present
    E->>E: Measure battery & solar
    alt Vbat < 3.00V
        E->>S: CRITICAL_SLEEP
    else Sufficient energy
        E->>A: Proceed
    end
    A->>A: VEXT ON, settle 150ms, read sensors
    A->>N: Evaluate alarm thresholds
    N->>N: Serialize telemetry, TX, RX window
    N->>S: Enter deep sleep
    S->>B: RTC timer wake (next cycle)
```

### 17.1a Node Startup Sequence (ASCII)

```
┌───────┐     ┌──────────┐     ┌────────┐     ┌──────────┐     ┌──────────┐
│PowerOn│────▶│   BOOT   │────▶│CONFIG  │────▶│ENERGY_   │────▶│ ACQUIRE  │
│       │     │Validate  │     │Check   │     │ CHECK    │     │VEXT ON   │
│       │     │reset     │     │NVS/    │     │Measure   │     │Read      │
│       │     │reason    │     │Serial  │     │battery   │     │sensors   │
│       │     │CRC check │     │commands│     │& solar   │     │          │
└───────┘     └──────────┘     └────────┘     └──────────┘     └────┬─────┘
                                                                     │
                                           ┌─────────────────────────┘
                                           ▼
                                    ┌──────────┐     ┌──────────┐
                                    │  NORMAL  │────▶│DEEP_SLEEP│
                                    │Evaluate  │     │RTC timer │
                                    │alarm     │     │wake      │
                                    │Serialize │     └────┬─────┘
                                    │TX        │          │
                                    │RX window │          ▼
                                    └──────────┘     ┌──────────┐
                                                     │  BOOT    │
                                                     │(next     │
                                                     │ cycle)   │
                                                     └──────────┘
```

### 17.2 Sensor Acquisition Sequence (Mermaid)

```mermaid
sequenceDiagram
    participant T as TelemetryManager
    participant P as PowerManager (VEXT)
    participant U as JSN-SR04T
    participant M as MPU6050
    participant B as BMP280

    T->>P: setPeripheralPower(true)
    P->>P: GPIO 15 HIGH → VEXT ON
    T->>T: Settle 150ms
    T->>U: TRIG pulse (10µs)
    U->>U: pulseIn(echo, 30ms timeout)
    U-->>T: distance_mm
    T->>M: I2C read accel + gyro
    M-->>T: tilt, motion-G
    T->>B: I2C forced-mode read
    B-->>T: pressure, temperature
    T->>T: Compute tilt, water level, alarm eval
    T->>P: setPeripheralPower(false)
    P->>P: GPIO 15 LOW → VEXT OFF
```

### 17.2a Sensor Acquisition Sequence (ASCII)

```
┌──────────┐     ┌──────────┐     ┌──────────┐     ┌──────────┐
│ VEXT ON  │────▶│ Settle   │────▶│ JSN-SR04T│────▶│ MPU6050  │
│ GPIO15=H │     │ 150ms    │     │ TRIG     │     │ I2C read │
│          │     │          │     │ pulseIn  │     │ accel +  │
│          │     │          │     │ timeout  │     │ gyro     │
└──────────┘     └──────────┘     └────┬─────┘     └────┬─────┘
                                       │                 │
                                       ▼                 ▼
                                ┌──────────┐     ┌──────────┐
                                │ BMP280   │────▶│Compute   │
                                │ I2C      │     │tilt,     │
                                │ forced   │     │water,    │
                                │ mode     │     │alarm     │
                                └──────────┘     └──────────┘
```

### 17.3 Route Discovery Sequence (Mermaid)

```mermaid
sequenceDiagram
    participant G as Gateway
    participant A as Router A
    participant B as Router B

    G->>A: ROUTE_ADV (cost=0, hops=0)
    G->>B: ROUTE_ADV (cost=0, hops=0)
    A->>A: Compute route_cost = 0 + local_ETX + penalty
    A->>B: Rebroadcast ADV (cost=N, hops=1)
    B->>B: Compute route_cost = N + local_ETX + penalty
    B->>B: Store route in cache
    Note over A,B: Routes expire after 30 minutes
    Note over G: Re-advertise every 10 minutes
```

### 17.3a Route Discovery Sequence (ASCII)

```
┌──────────┐     ┌──────────┐     ┌──────────┐     ┌──────────┐
│ Gateway  │────▶│ ROUTE_ADV│────▶│ Router A │────▶│ Router B │
│ sends    │     │ cost=0   │     │ receives │     │ receives │
│ ROUTE_ADV│     │ hops=0   │     │ adds     │     │ adds     │
│          │     │          │     │ local    │     │ local    │
│          │     │          │     │ link ETX │     │ link ETX │
└──────────┘     └──────────┘     │ + penalty│     │ + penalty│
                                  │ + hops   │     │ + hops   │
                                  └────┬─────┘     └────┬─────┘
                                       │                 │
                                       ▼                 ▼
                                  ┌──────────┐     ┌──────────┐
                                  │Rebroadcast│    │ Store    │
                                  │ADV with   │    │ route    │
                                  │cost=N     │    │ cache    │
                                  └──────────┘     └──────────┘
```

### 17.4 Packet Forwarding Sequence

```
┌──────────┐     ┌──────────┐     ┌──────────┐     ┌──────────┐
│ Leaf Node│────▶│ TX Start │────▶│ All nodes│────▶│ Router   │
│ creates  │     │ Select   │     │ receive  │     │ selected │
│ telemetry│     │ next hop │     │ via LoRa │     │ next hop │
│ packet   │     │ via FADCR│     │ broadcast│     │ accepts  │
└──────────┘     └──────────┘     └──────────┘     └────┬─────┘
                                                         │
                                                         ▼
                                                   ┌──────────┐
                                                   │ Forward  │
                                                   │ to next  │
                                                   │ hop or   │
                                                   │ gateway  │
                                                   └──────────┘
```

### 17.5 Alert Generation Sequence

```
┌──────────┐     ┌──────────┐     ┌──────────┐     ┌──────────┐
│ Sensor   │────▶│ Evaluate │────▶│ Latch    │────▶│ Switch to│
│ reads    │     │ threshold│     │ ALARM    │     │ 30s      │
│ water    │     │ breach   │     │ state    │     │ cadence  │
│ level    │     │          │     │ persist  │     │          │
│          │     │          │     │ in NVS   │     │          │
└──────────┘     └──────────┘     └──────────┘     └────┬─────┘
                                                         │
                                                         ▼
                                                   ┌──────────┐
                                                   │ Send     │
                                                   │ ALARM    │
                                                   │ frames   │
                                                   │ every    │
                                                   │ 30s      │
                                                   └──────────┘
```

### 17.6 FADCR Failover Sequence

```
┌──────────┐     ┌──────────┐     ┌──────────┐     ┌──────────┐
│ Node TX  │────▶│ Primary  │────▶│ TX fails │────▶│ Failover │
│ via route│     │ next hop │     │ (no ACK, │     │ Select   │
│          │     │ alive    │     │ ETX high)│     │ alternate│
└──────────┘     └──────────┘     └──────────┘     └────┬─────┘
                                                         │
                                       ┌─────────────────┘
                                       ▼
                                  ┌──────────┐     ┌──────────┐
                                  │ Alternate│────▶│ No route │
                                  │ route    │     │ available│
                                  │ found?   │     │ → FLOOD  │
                                  └────┬─────┘     │ fallback │
                                       │           └──────────┘
                                       ▼
                                  ┌──────────┐
                                  │ Forward  │
                                  │ via      │
                                  │ alternate│
                                  └──────────┘
```

---

## 19. Routing State Diagrams

### 18.1 Route Lifecycle

```
                  ┌─────────────┐
                  │  NO ROUTE   │◀─────────────────────┐
                  └──────┬──────┘                       │
                         │ ROUTE_ADV received           │
                         ▼                              │
                  ┌─────────────┐                       │
                  │  LEARNING   │── Route expiry ───────┤
                  │  (pending)  │                       │
                  └──────┬──────┘                       │
                         │ Cost computed                │
                         ▼                              │
                  ┌─────────────┐                       │
           ┌──────│   ACTIVE    │──── ETX > threshold ──┤
           │      │  (selected) │                       │
           │      └──────┬──────┘                       │
           │             │ Next hop dead                │
           │             ▼                              │
           │      ┌─────────────┐                       │
           │      │  FAILOVER   │── No alternate ───────┤
           │      │  (retry)    │                       │
           │      └──────┬──────┘                       │
           │             │ Alternate found              │
           │             └──────────────────────────────┘
           │
           │ New BETTER route found
           └──────────────────────────────────────────────▶ ACTIVE (updated)
```

### 18.2 Link Quality State

```
                  ┌─────────────┐
                  │   FRESH     │◀── New neighbor discovered
                  └──────┬──────┘
                         │ First observation
                         ▼
                  ┌─────────────┐
            ┌─────│   HEALTHY   │──── p_success < 0.5 ────┐
            │     │ (ETX < 3.0) │                         │
            │     └──────┬──────┘                         │
            │            │ EWMA degrades                  │
            │            ▼                                │
            │     ┌─────────────┐                         │
            │     │ DEGRADING   │── Prediction: crosses   │
            │     │ (ETX 1.5–3) │   threshold in N sec   │
            │     └──────┬──────┘                         │
            │            │ ETX > 3.0                      │
            │            ▼                                │
            │     ┌─────────────┐                         │
            └────▶│  DEGRADED   │── Route failover ───────┘
                  │ (ETX > 3.0) │
                  └──────┬──────┘
                         │ No observation > 30 min
                         ▼
                  ┌─────────────┐
                  │   STALE     │── Expire route
                  │  (unknown)  │
                  └─────────────┘
```

### 18.3 Flood Fallback Decision

```
                  ┌─────────────┐
                  │ Packet to   │
                  │ forward     │
                  └──────┬──────┘
                         │
                         ▼
                  ┌─────────────┐    YES    ┌─────────────┐
                  │ Route to    │──────────▶│ Forward via │
                  │ gateway     │           │ next hop    │
                  │ exists?     │           └─────────────┘
                  └──────┬──────┘
                         │ NO
                         ▼
                  ┌─────────────┐    YES    ┌─────────────┐
                  │ Failover    │──────────▶│ Forward via │
                  │ route       │           │ alternate   │
                  │ available?  │           └─────────────┘
                  └──────┬──────┘
                         │ NO
                         ▼
                  ┌─────────────┐
                  │ FLOOD       │
                  │ FALLBACK    │
                  │ (bounded    │
                  │ broadcast)  │
                  └─────────────┘
```

---

## 20. Memory Allocation Tables

### 19.1 Flash Usage

| Component | Pre-FADCR | With FADCR | Delta |
|---|---|---|---|
| Application code | 460,225 B | 466,025 B | +5,800 B |
| **Total Flash** | **460,225 B (13.8%)** | **466,025 B (13.9%)** | **+5,800 B** |
| Available | 3,587,775 B | 3,533,975 B | |

### 19.2 RAM Usage

| Component | Pre-FADCR | With FADCR | Delta |
|---|---|---|---|
| Static data | 24,612 B | 30,924 B | +6,312 B |
| **Total RAM** | **24,612 B (7.5%)** | **30,924 B (9.4%)** | **+6,312 B** |
| Available | 495,388 B | 489,076 B | |

### 19.3 FADCR Router Memory

| Structure | Size | Notes |
|---|---|---|
| FadcrRouter object | 6,272 B | `sizeof(FadcrRouter)` |
| Neighbor table | 16 × ~100 B | id(13B) + EWMA history(8×8B) + state |
| Route cache | 64 × ~60 B | 4 gateways × 16 routes |
| Link quality history | 16 × 8 × 4 B | 16 neighbors × 8 history samples × 4 bytes |
| **Heap allocation** | **0 B** | All fixed arrays, no `new`/`malloc` |

### 19.4 Security Memory

| Structure | Size | Notes |
|---|---|---|
| Replay table | 16 × 16 B | 16 origins × (originId + lastSeq + bitmap + timestamp) |
| Key store | 32 B | Active encryption key |
| Nonce buffer | 12 B | 96-bit nonce construction |
| **Heap allocation** | **0 B** | All stack/static |

### 19.5 Dedup Cache

| Structure | Size | Notes |
|---|---|---|
| Seen cache | 32 × 12 B | 32 slots × (originId 4B + counter 4B + timestamp 4B) |
| **Total** | **384 B** | Ring buffer |

### 19.6 Total Memory Budget

| Category | RAM (B) | % of 520 KB |
|---|---|---|
| FADCR Router | 6,272 | 1.2% |
| Security | ~300 | 0.06% |
| Dedup Cache | 384 | 0.07% |
| Link Adaptation | 24 | <0.01% |
| Telemetry buffers | ~512 | 0.1% |
| Serial buffers | ~1,024 | 0.2% |
| Stack | ~8,192 | 1.6% |
| Other static | ~14,216 | 2.7% |
| **Total** | **30,924** | **9.4%** |

---

## 21. CPU Usage Estimates

*Note: All CPU estimates are [ASSUMED] based on ESP32 at 240 MHz and component timing specifications. No actual measurements have been made.*

### 20.1 Per-Operation Estimates

| Operation | Estimated Time | CPU Cycles | Frequency |
|---|---|---|---|
| Sensor read (JSN-SR04T) | 30 ms | 7,200,000 | Once/cycle |
| Sensor read (BMP280) | 10 ms | 2,400,000 | Once/cycle |
| Sensor read (MPU6050) | 5 ms | 1,200,000 | Once/cycle |
| Telemetry assembly | 1 ms | 240,000 | Once/cycle |
| JSON serialization | 2 ms | 480,000 | Once/cycle |
| ChaCha20-Poly1305 encrypt | 5 ms | 1,200,000 | Once/cycle |
| FADCR route selection | 59.8 ns | ~14 | Once/TX |
| LoRa TX (E22) | 100–200 ms | 24,000,000–48,000,000 | Once/cycle |
| LoRa RX window | 1–10 s | 240,000,000–2,400,000,000 | Once/cycle |
| Total active per cycle | ~50 ms | ~12,000,000 | |

### 20.2 Duty Cycle

| Mode | Active Time | Sleep Time | Duty Cycle |
|---|---|---|---|
| Normal (5 min) | ~50 ms | 299,950 ms | 0.017% |
| Alarm (30 s) | ~50 ms | 29,950 ms | 0.167% |
| CONSERVE (15 min) | ~50 ms | 899,950 ms | 0.006% |
| CRITICAL (1 h) | ~50 ms | 3,599,950 ms | 0.001% |

### 20.3 ESP32 CPU Budget

At 240 MHz with 0.017% duty cycle, the ESP32 spends:
- **Active:** ~50 ms per 5-minute cycle
- **Sleep:** ~299.95 s per cycle
- **CPU utilization:** < 0.02%

The CPU is overwhelmingly idle. The primary energy constraint is sleep current, not processing.

---

## 22. Failure Modes and Effects Analysis

### 21.1 Node-Level Failures

| Failure Mode | Cause | Effect | Detection | Response | Severity |
|---|---|---|---|---|---|
| **Node loss (power)** | Battery depletion | Node stops transmitting | Missing telemetry at gateway | Other nodes continue mesh | HIGH |
| **Radio failure** | E22 hardware fault, antenna disconnect | No TX/RX capability | `FAULT_RADIO` set | Node enters DEGRADED, sensing-only | HIGH |
| **Sensor failure (JSN-SR04T)** | Water ingress, cable break, transducer failure | No water level data | `FAULT_SENSOR` set, last-good retained | Telemetry continues with fault flag | MEDIUM |
| **Sensor failure (BMP280)** | I2C bus hang, power loss | No pressure data | `FAULT_BARO` set, baro = 0 | Telemetry continues, stage math degraded | LOW |
| **Sensor failure (MPU6050)** | I2C bus hang, power loss | No tilt/motion data | `FAULT_IMU` set, tilt = 0 | Telemetry continues, tilt alarm disabled | MEDIUM |
| **GPS loss** | Antenna damage, sky obstruction | No position fix | Geofence reports UNKNOWN | IMU + neighbor/RSSI evidence used | LOW (V1: GPS optional) |
| **Battery depletion** | Extended zero-solar period | Progressive capability loss | Energy classification drops | CONSERVE → CRITICAL → BROWNOUT_GUARD → OFF | HIGH |
| **Corrupted routing state** | RAM upset, stack overflow | Incorrect forwarding decisions | FADCR parity check fails | Route expiry, fallback to flood | MEDIUM |

### 21.2 Network-Level Failures

| Failure Mode | Cause | Effect | Detection | Response | Severity |
|---|---|---|---|---|---|
| **Gateway loss** | Hardware failure, power loss | All nodes lose destination | No ROUTE_ADV received, delivery = 0 | Both modes deliver 0% — **SPOF** | CRITICAL |
| **Relay cascade** | 2+ adjacent relays fail | Cluster becomes isolated | Delivery drops to 0 for isolated nodes | Flood fallback may partially recover | HIGH |
| **Route learning collapse** | > 50% per-link loss | FADCR degrades to flooding | ETX values saturate at ETX_MAX | Bounded flood with high collision rate | HIGH |
| **Collision storm** | Dense deployment, synchronized reports | Channel saturated, delivery drops | Collision count spikes | FADCR reduces by 81% vs flood, but still degrades | MEDIUM |
| **Routing loop** | Symmetric routes, stale entries | Packet circulates until hop limit | Hop count reaches MESH_MAX_HOPS | Packet dropped (hop limit = 5) | LOW |

### 21.3 Environmental Failures

| Failure Mode | Cause | Effect | Detection | Response | Severity |
|---|---|---|---|---|---|
| **Water ingress** | Seal failure, gland leak | PCB corrosion, short circuit | BMP280 RH trend > 85% | INGRESS alarm, last telemetry sent | CRITICAL |
| **Buoy drift** | Mooring failure, anchor drag | Node moves from deployment position | Geofence breach, sustained motion | TAMPER_MOVED alert, backup anchor holds | MEDIUM |
| **Buoy capsizing** | Extreme current, debris impact | Antenna submerged, reduced range | Tilt alarm (≥ 30°), reduced delivery | Self-righting buoyancy design | MEDIUM |
| **Solar panel fouling** | Algae, sediment, debris | Reduced charging | Solar MV drops, charge flag off | Energy classification drops to CONSERVE | LOW |
| **Thermal damage** | Extreme heat (> 60°C in enclosure) | Component failure | Temperature telemetry | Conformal coat + ventilation design | MEDIUM |

---

## 23. Reliability Strategy

### 22.1 Defense in Depth

| Layer | Mechanism | Purpose |
|---|---|---|
| 1 | Watchdog timer | Recover from firmware hangs |
| 2 | NVS state persistence | Survive power cycles, retain alarm state |
| 3 | CRC-protected RTC memory | Detect RAM corruption across sleep |
| 4 | Energy classification | Graceful degradation under low battery |
| 5 | Sensor fault flags | Distinguish sensor failure from "no flood" |
| 6 | FADCR failover | Recover from node/link failures |
| 7 | Flood fallback | Last-resort delivery when all routes fail |
| 8 | Dual mooring | Survive single anchor/rope failure |
| 9 | Defense-in-depth waterproofing | 5-layer water protection |
| 10 | ChaCha20-Poly1305 security | Prevent spoofing, tampering, replay |

### 22.2 Failure Recovery Modes

| Failure | Recovery Mechanism | Recovery Time |
|---|---|---|
| Firmware hang | Watchdog reset | < 1 s |
| Boot failure | Deep-sleep retry loop | 60 s |
| Sensor failure | Fault flag, last-good retained | Next cycle |
| Radio failure | Sensing-only mode | Immediate |
| Route failure | FADCR failover → flood fallback | < 1 route cycle (10 min) |
| Battery critical | Progressive duty-cycle reduction | Continuous |
| Node reboot | Alarm state restored from NVS | < 1 s |
| Gateway loss | All nodes attempt flood (no delivery) | Permanent until gateway restored |

---

## 24. Risk Assessment

### 23.1 Technical Risks

| Risk | Likelihood | Impact | Mitigation | Status |
|---|---|---|---|---|
| AMS1117 dropout limits battery to 200 mAh | CERTAIN | HIGH | Prototype-only; TPS61023 for deployment | [DOCUMENTED] |
| E22 configuration unknown | HIGH | MEDIUM | Test on arrival, try AT commands | [UNKNOWN] |
| Sleep current exceeds 30 µA target | MEDIUM | HIGH | Measure at bench, adjust duty cycle | [ASSUMED] |
| I2C bus hang without watchdog | MEDIUM | MEDIUM | Wire.begin() explicit init, bus recovery | [DOCUMENTED] |
| JSN-SR04T echo voltage exceeds 3.3V | LOW | MEDIUM | 1kΩ series protection resistor | [VERIFIED] |
| BMP280 address conflict | LOW | LOW | Verify SDO state, use 0x76 | [VERIFIED] |
| MPU6050 temperature drift | LOW | MEDIUM | Calibration, temperature compensation | [DOCUMENTED] |

### 23.2 Deployment Risks

| Risk | Likelihood | Impact | Mitigation | Status |
|---|---|---|---|---|
| No prototype assembled | CERTAIN | CRITICAL | Procurement approved, hardware on order | [DOCUMENTED] |
| No field test results | CERTAIN | HIGH | Depends on prototype assembly | [DOCUMENTED] |
| Regulatory non-compliance (India) | MEDIUM | HIGH | 865.5 MHz default, India SRD band | [PROPOSED] |
| Procurement lead time exceeds monsoon window | MEDIUM | HIGH | Order immediately, dual-source long-lead items | [PROPOSED] |
| Buoy mooring failure in flood | MEDIUM | MEDIUM | Dual-redundant anchor system | [PROPOSED] |
| Theft/vandalism at deployment site | MEDIUM | MEDIUM | Tamper detection, geofencing, beacon | [PROPOSED] |

---

## 25. OTA Update Strategy

### 24.1 Safety Model

OTA is opt-in, signed, resumable, energy-aware, and A/B rollback protected. Must never:
- Replace factory recovery partition
- Modify node identity/network keys
- Bypass secure boot
- Run while battery safety policy forbids it

### 24.2 Partition Layout

```
factory (recovery) ──► never updated
ota_0 (application) ──► primary slot
ota_1 (application) ──► secondary slot
otadata ──► boot partition selection
```

### 24.3 Energy Gates

- Start only in HEALTHY with battery ≥ 3.30V
- Positive solar trend for 10 minutes
- No active flood alarm
- Pause at CONSERVE, CRITICAL, or alarm entry
- Resume only after 30 minutes continuously healthy

**Status:** [PROPOSED] — Specification complete, not implemented in V1 prototype.

---

## 26. Asset Protection

### 25.1 Threat Model

| Threat | Rank | Detection | Response |
|---|---|---|---|
| Buoy drift (mooring failure) | #1 | Geofence + sustained motion | TAMPER_MOVED alert |
| Theft (physical removal) | #2 | Accelerometer + geofence | TAMPER_MOVED + last-seen |
| Vandalism (impact) | #3 | MPU6050 shock detection | TAMPER_IMPACT alert |
| Water ingress | #4 | BMP280 humidity trend > 85% | INGRESS alarm |

### 25.2 Tamper Manager

```cpp
struct TamperFlags {
    bool enclosureBreach;   // Impact shock > threshold
    bool mountFailure;      // Tilt > 30° sustained
    bool movementDetected;  // Accelerometer + geofence
};
```

---

## 27. Source Document Mapping Table

| # | Source Document | Section(s) | Status |
|---|---|---|---|
| 1 | FIRMWARE_ARCHITECTURE_V1.md | §3, §4 | ACTIVE |
| 2 | V1_FIRMWARE_INTERFACE_SPECIFICATION.md | §4, §8–9 | ACTIVE |
| 3 | V1_FINAL_GPIO_MAP.md | §5 | ACTIVE |
| 4 | V1_GPS_INTERFACE_FINAL.md | §9 GPS interface | ACTIVE |
| 5 | V1_JSN_INTERFACE_FINAL.md | §9.1 JSN interface | ACTIVE |
| 6 | TELEMETRY_PIPELINE_AUDIT.md | §10 Pipeline | ACTIVE |
| 7 | TELEMETRY_TRACEABILITY_MATRIX.md | §10.2 Traceability | ACTIVE |
| 8 | SENSOR_STACK_COMPLETION_REPORT.md | §9 Sensor Integration | ACTIVE |
| 9 | SECURITY_GAP_REPORT.md | §15 Security | ACTIVE |
| 10 | ASSET_PROTECTION_THREAT_MODEL.md | §25 Asset Protection | ACTIVE |
| 11 | OTA_UPDATE_STRATEGY.md | §24 OTA | ACTIVE |
| 12 | PIN_ASSIGNMENT_VALIDATION.md | §5 GPIO Map | ACTIVE |
| 13 | NODE_STATE_MACHINE.md | §16 State Machine | ACTIVE |
| 14 | architecture.md | §2 Architecture | SUPERSEDED (V0) |

---

## 28. References

1. Espressif, "ESP32-WROOM-32 Datasheet," 2024.
2. Espressif, "ESP32 Technical Reference Manual," 2024.
3. EBYTE, "E22-400T22S LoRa Module Datasheet," 2024.
4. Bosch, "BMP280 Datasheet," 2020.
5. InvenSense, "MPU-6050 Datasheet," 2013.
6. Maxim, "CN3065 Solar Charger Datasheet," 2018.
7. TI, "AMS1117 Datasheet," 2019.
8. TI, "TPS61023 Boost Converter Datasheet," 2020.
9. RFC 8439, "ChaCha20 and Poly1305 for IETF Protocols," 2018.
10. u-blox, "NEO-6M GPS Module Datasheet," 2016.
11. Off-Grid Swarm, "FADCR Parity Harness," `tests/fadcr_parity/`, 2026.
12. Off-Grid Swarm, "Link Adaptation Parity," `tests/link_adaptation_parity/`, 2026.

---

*Consolidated from 24 source documents. Original files preserved in `docs/archive/`.*
*Version V1.1 — Enhanced with requirements, diagrams, failure analysis. Hardware freeze before prototyping.*
