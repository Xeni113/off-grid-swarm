# Off-Grid Swarm - V0 Hydrological Mesh Network

An autonomous, ultra-low-power, flood-resilient mesh communications network designed for remote river basin and flood plain monitoring.

Targeting: **ESP32-S3** + **SX1262 LoRa** + **MPU6050** + **JSN-SR04T** + **LiFePO4 battery** + **Solar charging**.

---

## 1. Repository Structure

```
off-grid-swarm/
├── README.md
├── docs/
│   ├── architecture.md      # Detailed system pinouts, power design, and protocol
│   └── roadmap.md           # Product lifecycle phases (V0 to V3)
├── hardware/
│   ├── README.md            # Hardware wiring connections and MOSFET power circuit
│   └── bill_of_materials.md # BOM pricing, specifications, and components list
├── research/
│   ├── README.md            # Research categorization overview
│   └── protocol_evaluation.md # Deep-dive routing protocol topology trade-offs
├── simulation/
│   ├── README.md            # Simulator configuration and run guides
│   └── mesh_simulator.py    # Discrete event pure Python network simulator
├── field-tests/
│   ├── README.md            # Field testing protocols (Range, Battery, self-healing)
│   └── test_log_template.md # Template for operators during field tests
└── firmware/
    ├── platformio.ini       # PlatformIO build configuration
    ├── include/
    │   └── hal_interface.h  # Hardware abstraction layer separating targets
    ├── src/
    │   ├── main.cpp         # Main setup/loop firmware entrypoint
    │   ├── config_manager   # EEPROM/NVS configuration loader
    │   ├── power_manager    # Battery reading, power rails switch, deep sleep
    │   ├── sensor_manager   # JSN-SR04T distance reading & MPU6050 tilt check
    │   ├── packet_manager   # JSON telemetry serialization / deserialization
    │   ├── lora_manager     # SPI driver, mesh deduplication, CSMA-backoff
    │   └── telemetry_manager # Node orchestrator and threshold alarm trigger
    └── test/
        ├── mocks/           # Arduino and device header mocks for native compilation
        └── test_native.cpp  # Unity target-independent unit tests
```

---

## 2. Firmware Architecture & Modules

The node firmware is designed with a **modular component-based architecture** in C++ to allow code reusability, testing on local developer PCs, and physical hardware deployment.

- **`config_manager`**: Reads and writes node properties (ID, frequency, TX power, water alarm levels) to ESP32 Non-Volatile Storage (NVS).
- **`power_manager`**: Interpolates LiFePO4 battery discharge curve, checks solar charging telemetry, toggles high-side P-channel MOSFET power switch pins, and initiates deep sleep state.
- **`sensor_manager`**: Implements 10us trigger pulse sequence for JSN-SR04T ultrasonic reading, triggers MPU6050, handles trigonometry for structural tilt calculations, and generates simulated waves if no physical hardware is found.
- **`packet_manager`**: Serializes telemetry readings into standard JSON payloads conforming to:
  `{"node":"BB01","water":145,"battery":82,"timestamp":123456}`
- **`lora_manager`**: Initializes RadioLib driver interface and implements low-overhead flooding routing including duplicate seen-packet deduplication caches (max 32 entries) and hop limit enforcement.
- **`telemetry_manager`**: Main state machine checking scheduling timers, evaluating alert triggers (water height > threshold or tilt > 30°), and controlling low-power transitions.

---

## 3. Network Simulation (Python)

To validate the mesh deduplication and flood-routing performance under various spatial node configurations, run the discrete event simulator:

```powershell
python simulation/mesh_simulator.py
```

The simulator models:
- Signal path loss drop probability based on geographical distance.
- Simultaneous transmission packet collision overlaps (interference).
- Random backoff delay (CSMA) and hop limits.

---

## 4. Local Development & Native Testing

To compile the codebase and run the unit test suite natively on your machine (without physical ESP32 boards):

1. **Verify Python Installation** (3.8+).
2. **Setup virtualenv & Install PlatformIO Core**:
   ```powershell
   python -m venv .venv
   # Windows:
   .venv\Scripts\Activate.ps1
   # Linux/Mac:
   source .venv/bin/activate
   
   pip install platformio
   ```
3. **Execute Unit Tests**:
   ```powershell
   cd firmware
   pio test -e native
   ```

To compile target binary for ESP32-S3 flashing:
```powershell
pio run -e esp32s3-devkitc-1
```

---

## 5. Licensing
Distributed under the MIT License. See `LICENSE` for details.
