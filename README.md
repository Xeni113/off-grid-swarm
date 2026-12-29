# Off-Grid Swarm — Flood-Monitoring Buoy Mesh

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
  builds. Diagnostic sketches are isolated from production compilation.
- `tools/flash.py`, `tools/gateway_logger.py`, `tools/dashboard.py`, and
  `tools/plot_benchmarks.py`: offline-friendly flash, serial logging, local
  dashboard, and figure generation utilities.
- `simulation/` and `tools/run_fadcr_sim.py`: existing mesh digital twin and a
  seeded, explicitly synthetic FADCR/shortest-hop comparison.
- [Architecture and field notes](docs/architecture.md): wiring, BOM, packet
  layout, routing model, regulations, and reproducibility instructions.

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
& $pio run -e buoy_01 -e buoy_02 -e gateway
```

Auto-detect exactly one supported USB serial adapter (CP210x, CH340, or
CH910x), or specify its COM port explicitly:

```powershell
& $python tools\flash.py buoy_01 --monitor
& $python tools\flash.py buoy_02 --port COM7 --monitor
& $python tools\flash.py gateway --port COM6 --monitor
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

## Reproduce the routing benchmark and tests

```powershell
& $python tools\run_fadcr_sim.py
& $python tools\plot_benchmarks.py
& $python -m unittest discover -s tests -p test_fadcr_cost.py
& $python simulation\test_simulator.py
```

The FADCR benchmark uses a fixed seed and synthetic link/battery inputs. Its
CSV, JSON summary, and charts are reproducible model outputs, **not field
measurements**. See the architecture note for assumptions and interpretation.
With the checked-in seed/topology, modeled mean PDR is 48.40%/49.60% for
FADCR (routine/critical priority) versus 50.35%/50.35% for shortest-hop.
These synthetic results do not show a PDR improvement from FADCR; they expose
the route-cost trade-off and should be reported as such in any presentation.

## Before a field trial

Calibrate the transducer height to the local datum, characterize the sensor
installation and battery divider, bench-test radio range and packet loss, and
verify every threshold against responsible hydrology experts. Validate
enclosure, corrosion, lightning, battery charging, antenna, and regional radio
compliance. Maintain an independent official warning channel and fail-safe
human procedure. The 433.92 MHz prototype frequency is not universally
license-exempt; check local WPC/telecommunications rules, permitted bandwidth,
duty cycle, output power, antenna gain, and EIRP before transmitting.
