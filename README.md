# Off-Grid Swarm — Flood-Monitoring Buoy Mesh

![ESP32-WROOM-32](https://img.shields.io/badge/MCU-ESP32--WROOM--32-blue)
![LoRa](https://img.shields.io/badge/Radio-433.92%20MHz-orange)
![Offline-first](https://img.shields.io/badge/Dashboard-Offline--first-brightgreen)

An offline-first ESP32/LoRa research prototype for measuring local water level
and relaying telemetry when cellular or Internet service is unavailable. The
project is motivated by flood exposure in the Brahmaputra basin, where low-cost
river observations can support research and community situational awareness.
It is **not** a certified flood-warning system, and no alert threshold or
coverage claim in this repository is a substitute for official forecasts.
The architecture note is written for independent science-fair review and
engineering-portfolio reproduction, with assumptions and limitations stated
explicitly. Project repository: [Xeni113/off-grid-swarm](https://github.com/Xeni113/off-grid-swarm).

## What is in this repository

- `src/main.cpp`, `include/config.h`, and root `platformio.ini`: production
  firmware, shared board settings, and `buoy_01`, `buoy_02`, and `gateway`
  builds. `us_gps_test` and the other diagnostic sketches are isolated from
  production compilation.
- `tools/flash.py`, `tools/gateway_logger.py`, `tools/dashboard.py`, and
  `tools/plot_benchmarks.py`: offline-friendly flash, serial logging, local
  dashboard, and figure generation utilities.
- `simulation/` and `tools/run_fadcr_sim.py`: existing mesh digital twin and a
  seeded, explicitly synthetic FADCR/shortest-hop/controlled-flooding comparison
  across three Brahmaputra-inspired scenarios.
- [Architecture and field notes](docs/architecture.md): wiring, BOM, packet
  layout, routing model, regulations, and reproducibility instructions.
- [V3.0 field deployment guide](docs/field_deployment.md): 48-byte protocol,
  mounting checklist, autonomy estimate, and exact offline build/flash commands.
- [Calibration and demo runbook](docs/calibration_and_demo_guide.md): datum,
  sensor checks, and supervised two-/three-board demo steps.
- [IEEE-style technical paper draft](docs/technical_paper.md): simulation
  results, model limitations, safety, and field roadmap.

## Three-command quickstart

Run from PowerShell at the repository root. The demo needs no hardware; run
command 3 from a second terminal while the dashboard is running.

```powershell
$env:PLATFORMIO_OFFLINE = "true"; .\.venv\Scripts\pio.exe run -e buoy_01 -e buoy_02 -e anchor_01 -e gateway -e buoy_sim
.\.venv\Scripts\python.exe tools\dashboard.py --demo
.\.venv\Scripts\python.exe tests\test_ground_station.py
```

## V3.0 field-ready milestone

The five production environments are `buoy_01` (role 1, ID 1), `buoy_02`
(role 1, ID 2), `anchor_01` (role 2, ID 201), `gateway` (role 0, ID 0), and
`buoy_sim` (role 1, ID 1 with hydrology simulation). They share the same
firmware source, 115200-baud serial settings, and pinned LoRa, NewPing,
TinyGPSPlus, ArduinoJson, BMP280, and Unified Sensor libraries. The legacy
`firmware/` PlatformIO project selects the root production source to avoid a
stale V2 packet implementation.

V3 telemetry/SOS/ACK/beacon frames are packed 48-byte little-endian packets
with CRC-16/CCITT-FALSE over the first 46 bytes. They carry source/destination,
last/next hop, hop count/TTL, sequence, fault mask, battery, FADCR cost,
hydrology, environmental, and GPS fields. The 48-byte field table and
FADCR cost equation are in the [field deployment guide](docs/field_deployment.md).
The gateway emits newline-delimited V3 JSON; the logger writes telemetry and
SOS rows to clean timestamped CSV files and tracks sequence-gap PDR per node.
The localhost:8050 dashboard has no external assets/CDNs and includes a
multi-node demo mode, SOS acknowledge/alert, SVG topology, sensor cards, trends,
and an offline GPS coordinate plot.

The reproducible FADCR suite exports `benchmarks/fadcr_comparison.csv` for
Baseline Calm, Monsoon Drift & Link Degradation, and Node Battery
Depletion/Failure. It compares FADCR, shortest-hop, and controlled flooding
and plots PDR, modeled end-to-end latency, modeled energy per delivered packet,
and modeled route recovery time. These outputs are simulation estimates, not
field measurements.

**[VERIFIED — SIMULATION]** Seed `20261229`, 400 trials per source/scenario,
five source nodes per scenario. The aggregate values below are reproduced from
the checked-in benchmark summary; all metrics are synthetic model outputs,
not field measurements.

| Scenario | Strategy | PDR (%) | Latency (ms) | Energy / delivered packet (J) | Recovery (ms) |
|---|---|---:|---:|---:|---:|
| Baseline Calm | FADCR | 46.85 | 384.00 | 0.14819 | 0 |
| Baseline Calm | Shortest-Hop | 49.95 | 336.00 | 0.13085 | 0 |
| Baseline Calm | Controlled Flooding | 90.20 | 379.86 | 0.14069 | 0 |
| Monsoon Drift & Link Degradation | FADCR | 43.25 | 948.00 | 0.15022 | 540 |
| Monsoon Drift & Link Degradation | Shortest-Hop | 46.95 | 1,956.00 | 0.13085 | 1,620 |
| Monsoon Drift & Link Degradation | Controlled Flooding | 88.25 | 700.72 | 0.14274 | 315 |
| Node Battery Depletion/Failure | FADCR | 42.75 | 1,200.00 | 0.16779 | 840 |
| Node Battery Depletion/Failure | Shortest-Hop | 43.50 | 2,850.00 | 0.14353 | 2,520 |
| Node Battery Depletion/Failure | Controlled Flooding | 55.40 | 851.42 | 0.10550 | 490 |

## V3.0 publication diagrams

These self-contained SVGs are generated offline with
`python tools/generate_diagrams.py`:

![Three-tier off-grid swarm system architecture](docs/diagrams/system_architecture.svg)

![Exact V3 48-byte SwarmPacket field and bit offsets](docs/diagrams/packet_frame_48b.svg)

![FADCR route decision flow and shortest-hop comparison](docs/diagrams/fadcr_routing_flow.svg)

![ESP32-WROOM-32 field node wiring diagram](docs/diagrams/hardware_wiring_esp32.svg)

## Hardware and wiring

| Device | ESP32 connection |
|---|---|
| RA-02 / SX1278 | SCK 18, MISO 19, MOSI 23, RESET 14, DIO0 26, NSS auto-probes 27 then 5 |
| BMP280 + MPU-6050/6500 | I2C SDA 21, SCL 22; addresses 0x76/0x77 and 0x68/0x69 |
| JSN-SR04T | Auto-probes TRIG/ECHO 32/33 then 4/2 |
| NEO-6M GPS | GPS TX → ESP32 RX 16; GPS RX ← ESP32 TX 17; 9600 baud |
| Battery divider | ADC GPIO 34; firmware assumes a 2:1 voltage multiplier |
| Safe indicator LED | GPIO 25; GPIO 2 remains available to the alternate sonar echo |

Use the complete safety/BOM notes in [docs/architecture.md](docs/architecture.md)
before connecting power or installing outdoors. In particular, never connect
5 V sensor echo directly to an ESP32 input, and keep an antenna connected to
the RA-02 whenever radio transmission is enabled.

## Offline build and flash (PowerShell)

The project expects its local PlatformIO environment at `.venv` (falling back
to `.venv-1` if `.venv` is absent). Set offline mode before **every**
PlatformIO CLI invocation:

```powershell
$pio = if (Test-Path '.venv\Scripts\pio.exe') { '.venv\Scripts\pio.exe' } else { '.venv-1\Scripts\pio.exe' }
$python = if (Test-Path '.venv\Scripts\python.exe') { '.venv\Scripts\python.exe' } else { '.venv-1\Scripts\python.exe' }
$env:PLATFORMIO_OFFLINE = "true"
& $pio run -e buoy_01 -e buoy_02 -e anchor_01 -e gateway -e buoy_sim
```

Auto-detect exactly one supported USB serial adapter (CP210x, CH340, or
CH910x), or specify its COM port explicitly:

```powershell
& $python tools\flash.py buoy_01 --port COM5
& $python tools\flash.py buoy_02 --port COM7
& $python tools\flash.py anchor_01 --port COM8
& $python tools\flash.py gateway --port COM6
& $python tools\flash.py buoy_sim --port COM5
```

Flash only a board whose physical role and port you have confirmed. The
dashboard and serial logger should not open the same COM port simultaneously.

## Ground station and data products

```powershell
& $python tools\gateway_logger.py --port COM6
& $python tools\dashboard.py --port COM6
```

Open [http://localhost:8050](http://localhost:8050). The page, CSS, and
JavaScript are served locally with no CDN or Internet dependency. For a
hardware-free demonstration, start it with `--demo` or use the dashboard
button to toggle simulated telemetry:

```powershell
& $python tools\dashboard.py --demo
```

CSV files are written to `benchmarks/`. Plot logged data and the routing
comparison (PNG and SVG) with:

```powershell
& $python tools\plot_benchmarks.py
```

Install optional host-side packages before going offline if they are not
already available: `pyserial` for USB adapter auto-detection, logging, and
live dashboard input, and `matplotlib` for charts. Explicit-port flashing uses
PlatformIO's uploader. The dashboard's demo mode uses only the Python standard
library.

## Isolated ultrasonic and GPS diagnostics

The `us_gps_test` target probes both sonar pulse pin pairs, SR04M-2 UART mode,
and GPS UART pin/baud combinations without compiling or changing production
`src/main.cpp`:

```powershell
$pio = if (Test-Path '.venv\Scripts\pio.exe') { '.venv\Scripts\pio.exe' } else { '.venv-1\Scripts\pio.exe' }
$env:PLATFORMIO_OFFLINE = "true"
& $pio run -e us_gps_test -t upload --upload-port COM8
& $pio device monitor -p COM8 -b 115200
```

Change `COM8` to the confirmed buoy port. The diagnostic uses GPIO 2 for the
alternate echo input; verify wiring and disconnect any attached GPIO 2 load if
it interferes with bootloader entry. Apply only the sensor's rated supply
voltage and level-shift a 5 V ECHO output before connecting it to ESP32 GPIO.
After collecting logs, restore the production image with
`& $pio run -e buoy_01 -t upload --upload-port COM8`.

Interpret the live lines as follows:

- `bytes=0` means the scanned GPS UART received no bytes; inspect GPS power,
  common ground, TX-to-RX wiring, and the selected port.
- `NMEA_OK>0` with `Fix=NO` means valid GPS sentences are arriving but a
  location fix is not yet available; test with an unobstructed sky view.
- `[US] TIMEOUT` means no valid sonar distance was measured. Check the selected
  pulse/UART mode, sensor-rated supply, common ground, echo level shifting, and
  a flat target within the sensor's usable range.

## Reproduce the routing benchmark and tests

```powershell
& $python tools\run_fadcr_sim.py
& $python tools\plot_benchmarks.py
& $python tests\test_ground_station.py
& $python -m unittest discover -s tests -p test_fadcr_cost.py
& $python simulation\test_simulator.py
```

The FADCR benchmark uses a fixed seed and synthetic link/battery inputs. Its
CSV, JSON summary, and charts are reproducible model outputs, **not field
measurements**. It compares three routing strategies across all three
scenarios; inspect the generated results before drawing conclusions. The
latency, energy, and route-recovery values are modeled estimates, not hardware
measurements.

## Before a field trial

Calibrate the transducer height to the local datum, characterize the sensor
installation and battery divider, bench-test radio range and packet loss, and
verify every threshold against responsible hydrology experts. Validate
enclosure, corrosion, lightning, battery charging, antenna, and regional radio
compliance. Maintain an independent official warning channel and fail-safe
human procedure. The 433.92 MHz prototype frequency is not universally
license-exempt; check local WPC/telecommunications rules, permitted bandwidth,
duty cycle, output power, antenna gain, and EIRP before transmitting.
