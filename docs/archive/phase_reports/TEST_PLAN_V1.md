# Test Plan — Off-Grid Swarm V1 (Frozen Hardware)

**Date:** 2026-08-19
**Hardware Freeze Version:** V1.0
**Target:** ESP32-WROOM-32 + EBYTE E22-400T22S (433 MHz)

> **CRITICAL:** This test plan supersedes all prior test docs that assumed ESP32-S3 + SX1262. The frozen hardware has different components requiring different test procedures.

---

## 1. Test Strategy Overview

### 1.1 Test Levels

| Level | Environment | Purpose | Tools |
|---|---|---|---|
| **Unit Tests** | Native (PC) | Verify individual modules | Google Test, Mocks |
| **Integration Tests** | ESP32 DevKit | Verify module interactions | PlatformIO, Serial |
| **Communication Tests** | 2+ ESP32 nodes | Verify LoRa mesh | Real hardware |
| **Sensor Tests** | ESP32 + sensors | Verify sensor drivers | Real sensors |
| **Power Tests** | ESP32 + bench supply | Verify power management | Multimeter, µA meter |
| **Failure-Mode Tests** | All above | Verify fault handling | Various |

### 1.2 Test Coverage Goals

| Category | Target | Notes |
|---|---|---|
| Unit test coverage | > 80% | Critical paths 100% |
| Integration test pass rate | 100% | All tests must pass |
| Communication reliability | > 95% | Packet delivery ratio |
| Sensor accuracy | ±5% | Within datasheet spec |
| Power consumption | Within budget | See Power Analysis |

---

## 2. Unit Tests (Native)

### 2.1 E22 Driver Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| U-E22-001 | AT command parse | Parse "OK" response | Success |
| U-E22-002 | AT command timeout | No response within timeout | Timeout error |
| U-E22-003 | AT command error | Parse "ERROR" response | Error returned |
| U-E22-004 | Configuration set | Set address, frequency, power | Success |
| U-E22-005 | Configuration read | Read back configuration | Values match |
| U-E22-006 | Mode switch | Switch between modes (Normal/Config/Sleep) | Success |
| U-E22-007 | Data send | Send byte array via UART | Bytes transmitted |
| U-E22-008 | Data receive | Receive byte array from UART | Bytes received |
| U-E22-009 | RSSI parse | Parse RSSI value from response | Correct value |
| U-E22-010 | Sleep command | Enter sleep mode | Success, current drops |

### 2.2 Packet Manager Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| U-PKT-001 | Encode packet | Encode MeshPacket to JSON | Valid JSON |
| U-PKT-002 | Decode packet | Decode JSON to MeshPacket | Fields match |
| U-PKT-003 | Sequence increment | Verify seq increments per packet | +1 each |
| U-PKT-004 | Hop count | Verify hops increments on forward | +1 each |
| U-PKT-005 | Payload size | Verify payload < MAX_PACKET_LEN | Under limit |
| U-PKT-006 | Invalid JSON | Decode malformed JSON | Error returned |
| U-PKT-007 | Missing fields | Decode JSON with missing fields | Default values |
| U-PKT-008 | Large payload | Encode 768-byte payload | Success |

### 2.3 FADCR Router Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| U-FADCR-001 | Learn route | Learn route from ADV packet | Route added |
| U-FADCR-002 | Update ETX | Update ETX on packet receive | ETX decreases |
| U-FADCR-003 | Select route | Select best route to gateway | Lowest ETX chosen |
| U-FADCR-004 | Failover | Kill best route, select backup | Backup selected |
| U-FADCR-005 | Flood fallback | No routes available | Flood tag used |
| U-FADCR-006 | Route expiry | Route not refreshed for timeout | Route removed |
| U-FADCR-007 | Hop limit | Packet exceeds max hops | Packet dropped |
| U-FADCR-008 | Duplicate detect | Receive duplicate packet | Second dropped |

### 2.4 Mesh Security Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| U-SEC-001 | Nonce construction | Build nonce from netId+hash+seq | Correct format |
| U-SEC-002 | Encrypt payload | Encrypt telemetry data | Ciphertext produced |
| U-SEC-003 | Decrypt payload | Decrypt ciphertext | Original data |
| U-SEC-004 | Wrong key | Decrypt with wrong key | Failure |
| U-SEC-005 | Replay detection | Receive duplicate nonce | Rejected |
| U-SEC-006 | Seq wrap | Sequence counter wraps at 65536 | Handled correctly |
| U-SEC-007 | AAD construction | Build additional authenticated data | Correct format |
| U-SEC-008 | Checkpoint | Checkpoint seq to NVS | Persisted correctly |

### 2.5 Link Adaptation Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| U-LA-001 | ETX-based decision | Low ETX → SAVE, high ETX → BOOST | Correct |
| U-LA-002 | Hysteresis | Avoid oscillation between states | Stable |
| U-LA-003 | Anti-oscillation | Require 3 consecutive evaluations | No flapping |
| U-LA-004 | SF selection | Select SF based on link quality | Correct SF |
| U-LA-005 | TX power selection | Select power based on link quality | Correct dBm |
| U-LA-006 | Airtime calculation | Calculate packet airtime | Within 5% |

### 2.6 Power Manager Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| U-PWR-001 | Voltage to % | Convert Li-ion voltage to percentage | Correct curve |
| U-PWR-002 | ADC calibration | Apply calibration factor | Accurate reading |
| U-PWR-003 | State transitions | LOW → CRITICAL → BROWNOUT | Correct thresholds |
| U-PWR-004 | VEXT control | Toggle GPIO 25 | Rail on/off |
| U-PWR-005 | Sleep preparation | Prepare for deep sleep | All peripherals off |
| U-PWR-006 | Wake handling | Handle wake from deep sleep | State restored |

---

## 3. Integration Tests (ESP32)

### 3.1 Boot Sequence Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| I-BOOT-001 | Cold boot | Power-on reset | All modules init |
| I-BOOT-002 | Warm boot | Deep sleep wake | State restored |
| I-BOOT-003 | Crash recovery | Watchdog reset | Recovery within 30s |
| I-BOOT-004 | NVS load | Load config from NVS | Values correct |
| I-BOOT-005 | NVS save | Save config to NVS | Persisted |

### 3.2 Sensor Integration Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| I-SENS-001 | BMP280 read | Read temperature and pressure | Values reasonable |
| I-SENS-002 | MPU6050 read | Read accelerometer and gyro | Values match tilt |
| I-SENS-003 | JSN-SR04T read | Read distance | Within ±5mm |
| I-SENS-004 | Multi-sensor | Read all sensors in sequence | All succeed |
| I-SENS-005 | VEXT switching | Toggle VEXT, verify sensors | Off/on correctly |
| I-SENS-006 | I2C bus recovery | Bus timeout, reset | Recovery successful |

### 3.3 LoRa Integration Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| I-LORA-001 | E22 init | Initialize E22 module | Success |
| I-LORA-002 | AT commands | Send AT commands | Responses correct |
| I-LORA-003 | Config set | Set frequency, power, address | Applied correctly |
| I-LORA-004 | Transparent TX | Send data in transparent mode | Received |
| I-LORA-005 | Transparent RX | Receive data in transparent mode | Decoded correctly |
| I-LORA-006 | Sleep/wake | Enter/exit sleep mode | Current drops/recovers |
| I-LORA-007 | RSSI read | Read RSSI value (if supported) | Reasonable value |
| I-LORA-008 | Error handling | E22 not responding | Reset and retry |

### 3.4 Telemetry Integration Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| I-TEL-001 | Payload build | Build telemetry payload | All fields present |
| I-TEL-002 | JSON encode | Encode to JSON | Valid JSON |
| I-TEL-003 | Packet wrap | Wrap in MeshPacket | Correct structure |
| I-TEL-004 | TX transmit | Send telemetry packet | Received by gateway |
| I-TEL-005 | RX receive | Receive telemetry at gateway | Fields correct |
| I-TEL-006 | Hop forwarding | Forward through intermediate node | Hops incremented |

---

## 4. Communication Tests (Multi-Node)

### 4.1 Basic Communication

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| C-COMM-001 | Direct TX/RX | Two nodes, 1m apart | Packet received |
| C-COMM-002 | Range test | Two nodes, 100m apart | Packet received |
| C-COMM-003 | Range test | Two nodes, 500m apart | Packet received |
| C-COMM-004 | Range test | Two nodes, 1km apart | Packet received |
| C-COMM-005 | Bidirectional | Both nodes send/receive | Both directions work |

### 4.2 Mesh Routing

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| C-MESH-001 | 2-hop chain | A→B→C | C receives A's packet |
| C-MESH-002 | 3-hop chain | A→B→C→D | D receives A's packet |
| C-MESH-003 | Failover | Kill B, A→C via flood | Packet delivered |
| C-MESH-004 | Route recovery | Restore B, A learns route | Route re-established |
| C-MESH-005 | Multi-path | Multiple routes available | Best route selected |

### 4.3 Packet Reliability

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| C-RELI-001 | Burst send | Send 100 packets rapidly | >95% delivered |
| C-RELI-002 | Duplicate detect | Send same packet twice | Second dropped |
| C-RELI-003 | Seq ordering | Send out-of-order packets | Delivered in order |
| C-RELI-004 | Large payload | Send 500-byte packet | Delivered correctly |
| C-RELI-005 | Small payload | Send 10-byte packet | Delivered correctly |

### 4.4 Gateway Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| C-GW-001 | Gateway receive | Multiple nodes → gateway | All received |
| C-GW-002 | Gateway forward | Gateway → nodes | Forwarded |
| C-GW-003 | ADV broadcast | Gateway sends ADV | All nodes receive |
| C-GW-004 | Route learning | Nodes learn routes from ADV | Routes established |
| C-GW-005 | Gateway isolation | Gateway offline | Nodes continue (flood) |

---

## 5. Sensor Tests (Real Hardware)

### 5.1 BMP280 Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| S-BMP-001 | I2C detection | Scan I2C bus | Address 0x76 found |
| S-BMP-002 | Temperature | Read in room (20-30°C) | ±2°C accuracy |
| S-BMP-003 | Pressure | Read at sea level | 950-1050 hPa |
| S-BMP-004 | Altitude | Calculate altitude from pressure | Within 10m |
| S-BMP-005 | Humidity | Read humidity | 0 (BMP280 has none) |
| S-BMP-006 | Sleep mode | Enter sleep, verify current | <1µA |
| S-BMP-007 | Forced mode | Single measurement | Correct values |
| S-BMP-008 | Bus recovery | Timeout, reset | Recovery works |

### 5.2 MPU6050 Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| S-MPU-001 | I2C detection | Scan I2C bus | Address 0x68 found |
| S-MPU-002 | Accelerometer flat | Place on flat surface | Z≈9.8, X/Y≈0 |
| S-MPU-003 | Accelerometer tilt | Tilt 45° | Angle ≈45° |
| S-MPU-004 | Gyroscope still | Place on stable surface | Values ≈0 |
| S-MPU-005 | Gyroscope rotate | Rotate sensor | Values change |
| S-MPU-006 | Temperature | Read internal temp | 20-30°C |
| S-MPU-007 | Sleep mode | Enter sleep, verify current | <10µA |
| S-MPU-008 | Tilt alarm | Tilt >30° | Alarm triggered |

### 5.3 JSN-SR04T Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| S-JSN-001 | Distance 100mm | Measure at 100mm | 95-105mm |
| S-JSN-002 | Distance 300mm | Measure at 300mm | 290-310mm |
| S-JSN-003 | Distance 500mm | Measure at 500mm | 490-510mm |
| S-JSN-004 | Distance 1000mm | Measure at 1000mm | 990-1010mm |
| S-JSN-005 | Timeout | No target (open air) | Timeout/error |
| S-JSN-006 | VEXT off | Disable VEXT | Current = 0 |
| S-JSN-007 | Rapid fire | Measure 10 times rapidly | All valid |
| S-JSN-008 | Echo level | Measure echo voltage | ≤3.3V |

### 5.4 Neo-6M GPS Tests (Optional)

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| S-GPS-001 | Power on | Enable VEXT, power GPS | Current drawn |
| S-GPS-002 | NMEA output | Read serial from GPS | Sentences received |
| S-GPS-003 | Cold start | First fix acquisition | 2-5 minutes |
| S-GPS-004 | Fix quality | Check fix type | 3D fix |
| S-GPS-005 | Position | Check lat/lon | Within 10m |
| S-GPS-006 | Satellites | Check satellite count | ≥4 |
| S-GPS-007 | Backup mode | Enter backup, verify current | <15µA |
| S-GPS-008 | VEXT off | Disable VEXT | GPS off |

---

## 6. Power Tests

### 6.1 Current Measurement Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| P-CURR-001 | ESP32 boot | Measure boot current | 30-50mA |
| P-CURR-002 | ESP32 idle | Measure idle current | 20-30mA |
| P-CURR-003 | ESP32 deep sleep | Measure sleep current | <20µA |
| P-CURR-004 | E22 TX | Measure TX current | 100-120mA |
| P-CURR-005 | E22 RX | Measure RX current | 5-8mA |
| P-CURR-006 | E22 sleep | Measure sleep current | <5µA |
| P-CURR-007 | BMP280 active | Measure active current | 2-3mA |
| P-CURR-008 | BMP280 sleep | Measure sleep current | <1µA |
| P-CURR-009 | MPU6050 active | Measure active current | 3-4mA |
| P-CURR-010 | MPU6050 sleep | Measure sleep current | <10µA |
| P-CURR-011 | JSN-SR04T active | Measure active current | 5-10mA |
| P-CURR-012 | VEXT off | Measure VEXT rail current | 0mA |
| P-CURR-013 | Total sleep | Measure total system sleep | <50µA (target) |
| P-CURR-014 | Total active | Measure total system active | <200mA |

### 6.2 Voltage Measurement Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| P-VOLT-001 | 3.3V rail | Measure LDO output | 3.3V ±0.1V |
| P-VOLT-002 | VEXT rail (ON) | Measure VEXT when ON | 3.3V ±0.1V |
| P-VOLT-003 | VEXT rail (OFF) | Measure VEXT when OFF | 0V |
| P-VOLT-004 | Battery ADC | Measure divider output | Scaled voltage |
| P-VOLT-005 | Solar ADC | Measure divider output | Scaled voltage |
| P-VOLT-006 | Dropout | Measure at VBAT=3.0V | LDO fails (expected) |

### 6.3 Battery Life Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| P-BATT-001 | Discharge curve | Log voltage over time | Li-ion curve |
| P-BATT-002 | Capacity test | Discharge from 4.2V to 3.0V | ~3000mAh |
| P-BATT-003 | Cycle test | Charge/discharge 10 cycles | Capacity stable |
| P-BATT-004 | Temperature | Operate at 35°C | No issues |
| P-BATT-005 | Self-discharge | Store 1 week, check voltage | <5% loss |

### 6.4 Solar Charging Tests

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| P-SOL-001 | Open circuit | Measure panel VOC | 6-7V |
| P-SOL-002 | Short circuit | Measure panel ISC | ~1A |
| P-SOL-003 | Max power | Measure at VMP | ~5W |
| P-SOL-004 | Charging | Connect to CN3065, measure | Current flows |
| P-SOL-005 | Full charge | Charge to 4.2V | Termination |
| P-SOL-006 | Cloudy day | Reduce light, measure | Reduced current |

---

## 7. Failure-Mode Tests

### 7.1 Sensor Failures

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| F-SENS-001 | BMP280 disconnected | Remove BMP280 | Fault flag, system continues |
| F-SENS-002 | MPU6050 disconnected | Remove MPU6050 | Fault flag, system continues |
| F-SENS-003 | JSN-SR04T disconnected | Remove JSN-SR04T | Fault flag, system continues |
| F-SENS-004 | I2C bus stuck | Pull SDA low | Bus recovery works |
| F-SENS-005 | Sensor timeout | Delay response | Timeout handled |
| F-SENS-006 | Invalid reading | Corrupt data | Rejected |

### 7.2 Radio Failures

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| F-RADIO-001 | E22 not responding | Disconnect E22 | Reset and retry |
| F-RADIO-002 | E22 AT fail | Invalid AT command | Error handled |
| F-RADIO-003 | No antenna | Transmit without antenna | PA protection (if any) |
| F-RADIO-004 | Interference | Operate near 433MHz source | Retry mechanism |
| F-RADIO-005 | Packet loss | Simulate 50% loss | Retry mechanism |
| F-RADIO-006 | Range exceeded | Node out of range | Flood fallback |

### 7.3 Power Failures

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| F-PWR-001 | Battery low | Discharge to 20% | Reduced sampling |
| F-PWR-002 | Battery critical | Discharge to 10% | No TX, sleep only |
| F-PWR-003 | Battery empty | Discharge to 5% | Emergency sleep |
| F-PWR-004 | Brownout | Sudden voltage drop | Graceful shutdown |
| F-PWR-005 | Solar disconnect | Remove panel | System continues |
| F-PWR-006 | Overcharge | Excessive solar | CN3065 terminates |

### 7.4 Software Failures

| Test ID | Test Name | Description | Expected Result |
|---|---|---|---|
| F-SW-001 | Watchdog timeout | Block main loop | WDT reset |
| F-SW-002 | Stack overflow | Deep recursion | Detected (if possible) |
| F-SW-003 | NVS corruption | Write invalid data | Recovery/reinit |
| F-SW-004 | Sequence wrap | seq > 65535 | Handled correctly |
| F-SW-005 | Memory leak | Allocate without free | Detected in testing |

---

## 8. Test Execution Schedule

### 8.1 Phase 1: Unit Tests (Week 1)

| Day | Tests | Focus |
|---|---|---|
| Day 1 | U-E22-001 to U-E22-010 | E22 driver |
| Day 2 | U-PKT-001 to U-PKT-008 | Packet manager |
| Day 3 | U-FADCR-001 to U-FADCR-008 | FADCR router |
| Day 4 | U-SEC-001 to U-SEC-008 | Mesh security |
| Day 5 | U-LA-001 to U-LA-006, U-PWR-001 to U-PWR-006 | Link adaptation + power |

### 8.2 Phase 2: Integration Tests (Week 2)

| Day | Tests | Focus |
|---|---|---|
| Day 1 | I-BOOT-001 to I-BOOT-005 | Boot sequence |
| Day 2 | I-SENS-001 to I-SENS-006 | Sensor integration |
| Day 3 | I-LORA-001 to I-LORA-008 | LoRa integration |
| Day 4 | I-TEL-001 to I-TEL-006 | Telemetry integration |
| Day 5 | Full system test | All modules together |

### 8.3 Phase 3: Communication Tests (Week 3)

| Day | Tests | Focus |
|---|---|---|
| Day 1 | C-COMM-001 to C-COMM-005 | Basic communication |
| Day 2 | C-MESH-001 to C-MESH-005 | Mesh routing |
| Day 3 | C-RELI-001 to C-RELI-005 | Packet reliability |
| Day 4 | C-GW-001 to C-GW-005 | Gateway tests |
| Day 5 | Multi-node stress test | All nodes together |

### 8.4 Phase 4: Sensor + Power Tests (Week 4)

| Day | Tests | Focus |
|---|---|---|
| Day 1 | S-BMP-001 to S-BMP-008 | BMP280 validation |
| Day 2 | S-MPU-001 to S-MPU-008 | MPU6050 validation |
| Day 3 | S-JSN-001 to S-JSN-008 | JSN-SR04T validation |
| Day 4 | P-CURR-001 to P-CURR-014 | Current measurements |
| Day 5 | P-BATT-001 to P-BATT-005, P-SOL-001 to P-SOL-006 | Battery + solar |

### 8.5 Phase 5: Failure-Mode Tests (Week 5)

| Day | Tests | Focus |
|---|---|---|
| Day 1 | F-SENS-001 to F-SENS-006 | Sensor failures |
| Day 2 | F-RADIO-001 to F-RADIO-006 | Radio failures |
| Day 3 | F-PWR-001 to F-PWR-006 | Power failures |
| Day 4 | F-SW-001 to F-SW-005 | Software failures |
| Day 5 | Full regression test | All tests pass |

---

## 9. Test Reports

### 9.1 Unit Test Report Template

```markdown
# Unit Test Report

**Date:** YYYY-MM-DD
**Tester:** [Name]
**Environment:** Native (PC)

## Summary
- Total tests: XX
- Passed: XX
- Failed: XX
- Skipped: XX

## Results

| Test ID | Test Name | Status | Notes |
|---|---|---|---|
| U-E22-001 | AT command parse | PASS | |
| U-E22-002 | AT command timeout | FAIL | Timeout too short |
| ... | ... | ... | ... |

## Failures

### U-E22-002: AT command timeout
- **Expected:** Timeout after 1000ms
- **Actual:** Timeout after 500ms
- **Root Cause:** Timer resolution issue
- **Fix:** Update timer implementation
```

### 9.2 Integration Test Report Template

```markdown
# Integration Test Report

**Date:** YYYY-MM-DD
**Tester:** [Name]
**Environment:** ESP32 DevKit + Peripherals

## Hardware Setup
- ESP32-WROOM-32 DevKit
- EBYTE E22-400T22S (433 MHz)
- BMP280 breakout
- MPU6050 breakout
- JSN-SR04T sensor

## Summary
- Total tests: XX
- Passed: XX
- Failed: XX
- Skipped: XX

## Results

| Test ID | Test Name | Status | Notes |
|---|---|---|---|
| I-BOOT-001 | Cold boot | PASS | |
| I-SENS-001 | BMP280 read | FAIL | I2C timeout |
| ... | ... | ... | ... |
```

### 9.3 Power Test Report Template

```markdown
# Power Test Report

**Date:** YYYY-MM-DD
**Tester:** [Name]
**Environment:** ESP32 + Bench Supply + Multimeter

## Measurements

### Current Consumption

| Component | Mode | Measured | Expected | Status |
|---|---|---|---|---|
| ESP32 | Boot | 42mA | 30-50mA | PASS |
| ESP32 | Idle | 25mA | 20-30mA | PASS |
| ESP32 | Deep sleep | 12µA | <20µA | PASS |
| E22 | TX (+22dBm) | 115mA | 100-120mA | PASS |
| E22 | RX | 7mA | 5-8mA | PASS |
| E22 | Sleep | 1.5µA | <5µA | PASS |
| BMP280 | Active | 2.8mA | 2-3mA | PASS |
| BMP280 | Sleep | 0.1µA | <1µA | PASS |
| MPU6050 | Active | 3.7mA | 3-4mA | PASS |
| MPU6050 | Sleep | 6µA | <10µA | PASS |
| JSN-SR04T | Active | 8mA | 5-10mA | PASS |
| **Total** | **Sleep** | **5.3mA** | **<50µA** | **FAIL** |

### Failure Analysis
- AMS1117 quiescent = 5mA (dominates sleep budget)
- Recommendation: Replace with switching regulator

### Battery Life Estimate
- With AMS1117: 1.3 days (CRITICAL)
- With buck-boost: 20 days (acceptable)
```

---

## 10. Test Tools and Scripts

### 10.1 Native Test Runner

```bash
# Run all unit tests
cd firmware && cmd //c "test\\run_native_msvc.bat"

# Run specific test suite
cd firmware && cmd //c "test\\run_native_msvc.bat" --filter="E22*"
```

### 10.2 ESP32 Test Sketch

```cpp
// test_sketch.ino — Integration test sketch

#include <Arduino.h>
#include "hal_interface.h"
#include "e22_driver.h"
#include "sensor_manager.h"

void setup() {
    Serial.begin(115200);
    delay(1000);
    
    Serial.println("=== Integration Test ===");
    
    // Test E22
    E22Driver e22(Serial1, 27, 26, 4);
    if (e22.begin()) {
        Serial.println("[PASS] E22 init");
    } else {
        Serial.println("[FAIL] E22 init");
    }
    
    // Test BMP280
    // ... sensor tests ...
    
    // Test MPU6050
    // ... sensor tests ...
    
    // Test JSN-SR04T
    // ... sensor tests ...
}

void loop() {
    // Continuous test if needed
}
```

### 10.3 Current Measurement Script

```python
# measure_current.py — Log current over time

import serial
import time
import csv

def measure_current(duration_seconds, interval_seconds):
    """Measure current from bench supply via serial."""
    # ... implementation ...
    
if __name__ == "__main__":
    measure_current(3600, 10)  # 1 hour, 10s intervals
```

---

## 11. Acceptance Criteria

### 11.1 Unit Tests

| Criteria | Requirement |
|---|---|
| All unit tests pass | 100% |
| Code coverage | >80% |
| Critical paths | 100% coverage |

### 11.2 Integration Tests

| Criteria | Requirement |
|---|---|
| All integration tests pass | 100% |
| No crashes | 0 crashes in 24h |
| No memory leaks | Stable memory usage |

### 11.3 Communication Tests

| Criteria | Requirement |
|---|---|
| Packet delivery (1m) | >99% |
| Packet delivery (100m) | >95% |
| Packet delivery (500m) | >90% |
| Mesh routing | Works (multi-hop) |
| Failover | Works (flood fallback) |

### 11.4 Sensor Tests

| Criteria | Requirement |
|---|---|
| BMP280 accuracy | ±2°C, ±1hPa |
| MPU6050 accuracy | ±3° tilt |
| JSN-SR04T accuracy | ±5mm |

### 11.5 Power Tests

| Criteria | Requirement |
|---|---|
| ESP32 deep sleep | <20µA |
| E22 sleep | <5µA |
| Total sleep | <50µA (target) |
| Battery life (no solar) | >7 days (with buck-boost) |
| Solar charging | Works (CN3065) |

### 11.6 Failure-Mode Tests

| Criteria | Requirement |
|---|---|
| Sensor failure | System continues |
| Radio failure | Reset/retry works |
| Power failure | Graceful shutdown |
| Software failure | Watchdog recovery |

---

**END OF TEST PLAN**
