# Off-Grid Swarm - V0 Hydrological Mesh Network

An autonomous, ultra-low-power, flood-resilient mesh communications network designed for remote river basin and flood plain monitoring.

Targeting: **ESP32-S3** + **SX1262 LoRa** + **MPU6050** + **JSN-SR04T** + **LiFePO4 battery** + **Solar charging**.

---

## 1. Repository Structure

```
off-grid-swarm/
├── README.md
├── TEST_RESULTS.md          # Build gates + feature verification (updated 2026-08-16)
├── docs/
│   ├── V1_HARDWARE_ARCHITECTURE.md  # V1 buoy hardware architecture (single-selection; freeze pending)
│   ├── hardware/            # V1 deployment package: 01..14 + BOM_FINAL, PIN_MAPPING,
│   │                        #   WIRING_DIAGRAMS, ASSEMBLY_GUIDE, PROCUREMENT_GUIDE, checklists
│   ├── MESH_PROTOCOL.md     # TARGET design (binary protocol) — NOT the shipped firmware
│   ├── REPOSITORY_INVENTORY.md / TEST_COVERAGE_AUDIT.md / REPRODUCIBILITY_AUDIT.md /
│   │   CONTRADICTION_REPORT.md / PROCUREMENT_READINESS.md / CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md
│   │   # independent audit deliverables (2026-08-16)
│   └── architecture.md      # SUPERSEDED V0 design
├── hardware/archive/        # V0 BOM/wiring — ARCHIVED, do not purchase (banners present)
├── research/
│   ├── README.md
│   └── protocol_evaluation.md # Protocol trade-off study (flood-with-dedup chosen)
├── simulation/
│   ├── mesh_simulator.py    # Discrete-event digital twin (flood + FADCR modes)
│   ├── fadcr.py             # ETX routing engine (simulation; firmware port in src/fadcr_router.h)
│   ├── test_simulator.py    # 127 asserts, all PASS
│   ├── campaigns.py         # Committed campaign harness (reproducibility)
│   └── output/              # Regenerated campaign results (CSV/JSON/TXT)
├── field-tests/
│   ├── README.md            # Field test protocols (range, battery, self-healing)
│   └── test_log_template.md # Template only — no field results recorded yet
└── firmware/
    ├── platformio.ini       # PlatformIO build config (esp32s3-devkitc-1, Arduino)
    ├── include/hal_interface.h  # HAL: 13 base pins + 6 optional V1.1 pins
    ├── src/                 # main, config, power, sensor, packet, lora, telemetry
    │   └── asset_protection/  # GPS/NMEA, geofence, tamper, movement, recovery, DB (V1.1 add-ons)
    └── test/                # test_native.cpp (20 tests), mocks/, run_native_msvc.bat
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
