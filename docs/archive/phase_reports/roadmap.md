# Product Development Roadmap - Off-Grid Swarm

This document details the release milestones and feature development lifecycle of the **Off-Grid Swarm** hydrological mesh network.

---

## Phase 0: Software Architecture & Simulation (Current Milestone)
*Goal: Establish robust firmware architecture and validate network topology via simulation.*

- [x] **Modular Firmware Structure**: Partition code into decoupled subsystems (Config, Power, Sensor, Packet, LoRa, and Telemetry managers).
- [x] **Network Serialization Format**: Implement compact JSON telemetry payloads conforming to gateway standards.
- [x] **Native Test Suite**: Support compiling and testing core business logic (packets, routing, power math) on standard PC compilers.
- [x] **Mesh Protocol Emulation**: Build a Python-based network simulator to model broadcast storms, collisions, packet drops, and hop limits.

---

## Phase 1: Bench Prototyping & Driver Verification (Next Milestone)
*Goal: Assemble initial hardware boards on breadboards to verify electrical interfaces and actual sensor performance.*

### Task List:
- [ ] **Hardware Board Assembly**: Connect ESP32-S3 DevKitC-1 to SX1262 LoRa module (SPI), MPU6050 (I2C), and JSN-SR04T (GPIO).
- [ ] **Electrical Verification**: Measure sleep current via digital multimeter or power profiler (target sleep draw < 20 µA).
- [ ] **JSN-SR04T Field Calibration**: Calibrate ultrasonic readings against actual water distance in high-moisture settings to eliminate echo jitter.
- [ ] **Battery Discharge Testing**: Track LiFePO4 cells over a standard discharge curve to calibrate NVS voltage-to-percentage coefficients.

---

## Phase 2: Custom PCB & Enclosure Design
*Goal: Move from breadboard to a deployable, ruggedized physical node.*

### Hardware Tasks:
- [ ] **Custom Schematic Design**: Draw custom board including:
  - ESP32-S3-WROOM-1 module.
  - SX1262 LoRa frontend (with appropriate RF impedance matching and SMA antenna connector).
  - CN3152 LiFePO4 Solar charger charging circuit.
  - Power isolation MOSFET switches.
- [ ] **PCB Layout**: 2-layer PCB layout with dedicated ground planes to ensure high RF sensitivity.
- [ ] **IP68 Enclosure Design**: Design a 3D-printable enclosure featuring double-gasket seals, waterproof cable glands for the ultrasonic sensor, and an integrated solar panel bracket.

---

## Phase 3: Field Deployment & Gateway Setup
*Goal: Deploy a 5-node swarm on a local river basin and stream data to a web portal.*

- [ ] **Gateway Node Integration**: Build a dual-interface Gateway Node containing:
  - LoRa SX1262 receiver.
  - Cellular module (LTE-M/NB-IoT or WiFi link) to bridge mesh packets to the internet.
- [ ] **Web Dashboard**: Set up a simple dashboard (e.g. Grafana or a custom web app) to map node battery levels, solar voltages, river levels, and structural tilt.
- [ ] **Swarm Ranging Field Tests**: Test physical link range (RSSI vs. SNR) under heavy vegetation, water vapor, and terrain obstacles.
