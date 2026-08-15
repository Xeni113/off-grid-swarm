# Project Test Suite Directory

This directory is the entry point for project testing. There are two automated suites plus build gates.

## 1. Firmware Unit Tests

- **Location:** `firmware/test/test_native.cpp` (10 tests, all PASS)
- **Coverage:** packet codec + fault flags, packet validation rejection, config setters/validation, energy classification + hysteresis, LoRa dedup + RX length guard.
- **Runners:**
  - With gcc/g++: `cd firmware && pio test -e native`
  - Without gcc (e.g. Windows ARM64 + VS BuildTools only): `cd firmware && test\run_native_msvc.bat`

## 2. Network Mesh Simulation (Digital Twin)

- **Location:** `simulation/mesh_simulator.py`, `simulation/fadcr.py`
- **Tests:** `simulation/test_simulator.py` (28 asserts, all PASS) — plain Python, no dependencies.
- **Run:** `python simulation/test_simulator.py`
- **Scenario runs:** `python simulation/mesh_simulator.py` (flood demo), `--scenario sustained --cycles N`, `--fadcr-demo`.

## 3. Build Gates

| Gate | Command | Status |
|---|---|---|
| ESP32-S3 firmware | `cd firmware && python -m platformio run -e esp32s3-devkitc-1` | PASS |

## 4. Coverage report

See `docs/TEST_COVERAGE_REPORT.md` for the requirement-to-test map, coverage gaps, and the HIL checklist that hardware bring-up must close.
