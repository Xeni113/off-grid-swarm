# System Architecture - Off-Grid Swarm V0

> **SUPERSEDED (V0, 2026-08-12).** This document describes the V0 prototype: single 3200 mAh cell, "multi-year" endurance, 100 kΩ dividers. The **V1** design supersedes it for any purchase or build: `docs/V1_HARDWARE_ARCHITECTURE.md` + `docs/hardware/` (15-file package) — 2× LiFePO4 3200 mAh, 6-month target, 1 MΩ-class dividers, 865–867 MHz, MS5837/BME280. Pin table below still matches `firmware/include/hal_interface.h` for the 13 base pins. (Audit: `docs/CONTRADICTION_REPORT.md` C11.)

## Overview

**Off-Grid Swarm** is an autonomous, ultra-low-power, flood-resilient mesh communication system designed for remote river basins and flood plains. It utilizes low-cost ESP32-S3 microcontrollers and SX1262 LoRa transceivers to report real-time hydrological data (water level, river flow, node tilt) over a multi-hop mesh network without relying on cellular networks or power grid infrastructure.

```mermaid
graph TD
    A[JSN-SR04T Sensor] -->|Trig/Echo| B(ESP32-S3 Microcontroller)
    C[MPU6050 IMU] -->|I2C| B
    D[LiFePO4 Battery] -->|Voltage Divider| B
    E[Solar Panel] -->|Voltage Divider| B
    B -->|SPI| F[SX1262 LoRa Transceiver]
    G[Solar Charger] -->|Charges| D
    B -->|Vext MOSFET Gate| H[Peripheral Power Rail]
    H -->|Switchable VCC| A
    H -->|Switchable VCC| C
```

---

## 1. Hardware Pinout Mapping

| Component | Pin Function | ESP32-S3 GPIO | Description |
|-----------|--------------|---------------|-------------|
| **SX1262 LoRa** | SPI NSS (CS) | GPIO 8 | SPI Chip Select |
| | SPI SCK | GPIO 9 | SPI Serial Clock |
| | SPI MOSI | GPIO 10 | SPI Master-Out Slave-In |
| | SPI MISO | GPIO 11 | SPI Master-In Slave-Out |
| | NRESET | GPIO 12 | Hardware Reset |
| | BUSY | GPIO 13 | SX1262 Busy State Line |
| | DIO1 | GPIO 14 | Interrupt Line (TX/RX Done) |
| **MPU6050 IMU**| I2C SDA | GPIO 4 | I2C Data Line |
| | I2C SCL | GPIO 5 | I2C Clock Line |
| **JSN-SR04T** | Trigger | GPIO 6 | Ultrasonic Pulse Trigger |
| | Echo | GPIO 7 | Ultrasonic Echo Pulse |
| **Power Control**| Battery ADC | GPIO 2 | LiFePO4 Voltage Reading |
| | Solar ADC | GPIO 1 | Solar Panel Voltage Reading |
| | Vext Control | GPIO 15 | Enable/Disable peripheral VCC rail |

---

## 2. Power Subsystem & Energy Budgeting

To achieve multi-year lifespans from a single 3200mAh 18650 LiFePO4 cell, the swarm node implements aggressive hardware-level power isolation.

### 2.1 Peripheral Isolation
A high-side P-channel MOSFET switch controls the `Vext` power rail feeding the JSN-SR04T and the MPU6050. When the microcontroller enters deep sleep, `GPIO 15` is pulled LOW, completely cutting the leakage currents of these sensors to less than **1 µA**. The SX1262 LoRa transceiver is placed in internal deep sleep mode via SPI command.

### 2.2 Power Consumption Profiles
- **Deep Sleep State**: ~15 µA (ESP32-S3 RTC timer running, LoRa in sleep, Vext shut down).
- **Active Sensing State**: ~15 mA (Microcontroller running at 160MHz, sensors powered, LoRa IDLE).
- **Transmission State (LoRa TX)**: ~120 mA (SX1262 transmitting at +22 dBm).
- **Reception State (LoRa RX)**: ~20 mA (SX1262 active listening window).

### 2.3 Solar Harvesting
A CN3152 or CN3065 solar charge controller monitors solar panel production and regulates voltage safely into the 3.2V nominal LiFePO4 battery (cutoff at 3.65V). Battery telemetry is read using a high-impedance 100kΩ/100kΩ resistor divider to avoid parasitic current draw.

---

## 3. Communication & Mesh Routing Protocol

The system utilizes a simple and robust **Mesh Flooding Protocol with Packet Deduplication**, optimized for low-bandwidth, high-reliability flood alert swarms.

```
       [ Node A ]
        /      \
    (Hop 1)   (Hop 1)
      /          \
  [ Node B ]   [ Node C ]
      \          /
    (Hop 2)   (Hop 2)
      \          /
       [ Node D ]
```

### 3.1 Network Deduplication Cache
Each mesh packet contains a unique `node` string and a `seq` (sequence ID) counter. Nodes maintain a circular lookup table of the last 32 successfully processed `(node_id, seq)` pairs. If an incoming packet matches an entry in the table, it is immediately discarded.

### 3.2 Hop Limitation
To prevent endless broadcasts (packet loops), each packet is tagged with a `hops` counter initialized to `0`. Each forwarding node increments `hops` by 1. If `hops >= 5`, the packet is dropped.

### 3.3 CSMA/CA Backoff
To avoid frame collisions when multiple nodes receive and attempt to retransmit a broadcast packet simultaneously, each forwarder implements a randomized backoff delay (ranging between 100ms and 500ms) before retransmitting the payload.

### 3.4 Telemetry and Alarm State Machine
Nodes normally sleep for 5 minutes (`txIntervalMs = 300000`), wake up, broadcast telemetry, open a 5-second listening window to route packets from child nodes, and go back to sleep.
If the sensor readings exceed critical limits:
1. Water level height exceeds **200 mm**.
2. Node tilt angle exceeds **30°** (indicating the node has been dislodged or knocked over by debris).

The node enters **ALARM State**:
- Sleep interval is reduced to 30 seconds (`alarmIntervalMs = 30000`).
- The node remains in active routing/broadcasting mode until the flood recedes, maximizing network throughput during disasters.
