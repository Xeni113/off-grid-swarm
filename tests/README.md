# Project Test Suite Directory

This directory is the entry point for project testing. There are two automated suites plus build gates.

## 1. Firmware Unit Tests

- **Location:** `firmware/test/test_native.cpp` (**44 tests, all PASS**) — incl. G16/G17 driver vectors, the **FADCR firmware port** (router unit tests, 152-op simulator parity replay, mesh-routing integration, perf measurement), the **mesh security layer** (RFC 8439 ChaCha20-Poly1305: RFC vectors, 39 differential AEAD cases, tamper/replay rejection, mesh integration, perf), and the **adaptive link layer** (61-op simulator parity replay, engine unit, LoRaManager integration, perf).
- **FADCR parity gate:** `python tests/fadcr_parity/run_parity.py` (simulator = source of truth; firmware must reproduce its decisions).
- **Security parity gate:** `python tests/security_parity/run_parity.py` (RFC-8439-verified Python reference = source of truth; firmware must reproduce ciphertexts + tags byte-for-byte).
- **Link-adaptation parity gate:** `python tests/link_adaptation_parity/run_parity.py` (simulator = source of truth; firmware must reproduce every SF/TX-power/mode decision).
- **Coverage:** packet codec + fault flags, packet validation rejection, config setters/validation, energy classification + hysteresis, LoRa dedup + RX length guard, sensor driver vectors, FADCR routing.
- **Runners:**
  - With gcc/g++: `cd firmware && pio test -e native`
  - Without gcc (e.g. Windows ARM64 + VS BuildTools only): `cd firmware && test\run_native_msvc.bat`

## 2. Network Mesh Simulation (Digital Twin)

- **Location:** `simulation/mesh_simulator.py`, `simulation/fadcr.py`, `simulation/link_adaptation.py`
- **Tests:** `simulation/test_simulator.py` (146 asserts, all PASS) — plain Python, no dependencies.
- **Run:** `python simulation/test_simulator.py`
- **Scenario runs:** `python simulation/mesh_simulator.py` (flood demo), `--scenario sustained --cycles N`, `--fadcr-demo`.

## 3. Build Gates

| Gate | Command | Status |
|---|---|---|
| V3 ESP32 roles | `pio run -e buoy_01 -e buoy_02 -e anchor_01 -e gateway -e buoy_sim` | Offline build |

## 4. Ground-station verification

- **Location:** `tests/test_ground_station.py`
- **Coverage:** V3 gateway JSON parsing, sequence-gap PDR, and local dashboard
  HTML/API demo and SOS acknowledgment endpoints; no hardware or serial port.
- **Run:** `python tests/test_ground_station.py`

## 5. Coverage report

See `docs/TEST_COVERAGE_REPORT.md` for the requirement-to-test map, coverage gaps, and the HIL checklist that hardware bring-up must close.
