# Off-Grid Swarm: architecture, assembly, and reproducibility

## Purpose and evidence boundary

This ESP32/LoRa research prototype is designed to collect river-stage and
environmental context and pass short telemetry frames across a small,
infrastructure-independent mesh. The Brahmaputra basin motivates the work:
large river systems and intermittent connectivity make timely local
observations valuable. The firmware and charts do not establish hydrological
accuracy, warning lead time, radio coverage, battery autonomy, or safety
certification. Thresholds below are demonstration settings only.

## System architecture

1. A buoy samples ultrasonic distance, BMP280 temperature/pressure, MPU-family
   accelerometer orientation/motion, GPS, and the battery ADC independently.
   GPS loss and intermittent ultrasonic misses do not stop the remaining
   sensors or the telemetry schedule.
2. The buoy derives stage from the calibrated transducer datum, builds a
   compact binary telemetry packet, computes a CRC-16, and transmits over
   SX1278 LoRa.
3. Buoys suppress duplicate `(source, sequence)` pairs and may relay unseen
   packets after a randomized 40–219 ms contention delay while decrementing
   TTL. This is a simple randomized relay, not a fully scheduled or
   acknowledged MAC.
4. The gateway validates packets and writes one JSON object per line to USB
   serial at 115200 baud. Local scripts can log CSV, compute sequence-gap PDR,
   and serve a browser dashboard without Internet access.
5. A task watchdog is configured for a 15-second timeout and serviced in the
   main loop. It is a recovery mechanism, not proof of unattended reliability.

## Bill of materials (one buoy; verify exact module revisions)

| Qty | Component | Integration / assembly note |
|---:|---|---|
| 1 | ESP32 DevKit / `esp32dev` compatible module | Use a stable 3.3 V board and suitable regulator/current capacity |
| 1 | RA-02 SX1278 LoRa module + matching 433 MHz antenna | 3.3 V only; connect antenna before transmission |
| 1 | JSN-SR04T waterproof ultrasonic transducer/controller | Controller electronics still need a dry enclosure |
| 1 | BMP280 pressure/temperature breakout | Atmospheric sensor; not a submerged water-pressure sensor |
| 1 | MPU-6050/6500 compatible accelerometer module | Confirm I2C voltage compatibility and mounting orientation |
| 1 | u-blox NEO-6M-compatible GPS module | UART at 9600 baud; test sky view and backup supply |
| 1 | Battery pack and chemistry-matched protected charger | Capacity, protection, solar charging, and runtime are not specified by firmware |
| 2 | Divider resistors for battery measurement | Choose ratio for maximum charged-pack voltage; calibrate ADC multiplier |
| 1 | ECHO level shifter or resistor divider | Required if sonar ECHO can reach 5 V; ESP32 GPIO is not 5 V tolerant |
| 1 | 3.3 V-compatible LED and series resistor | GPIO 25 indicator |
| as needed | Common-ground wiring, connectors, cable glands, sealed enclosure, mounting | Test water ingress, condensation, strain relief, and corrosion |

Do not treat this list as a procurement-qualified or safety-certified BOM.
Select battery, charger, solar panel, enclosure, antenna, and protection parts
for the intended environment and verify the assembled system experimentally.
Never charge a cell chemistry with an incompatible charger.

## Verified ESP32 GPIO map

| Bus / device | ESP32 GPIO | Notes |
|---|---:|---|
| I2C SDA / SCL | 21 / 22 | BMP280 0x76/0x77; MPU 0x68/0x69 |
| LoRa SPI SCK / MISO / MOSI | 18 / 19 / 23 | SPI bus |
| LoRa NSS / RESET / DIO0 | 27 then 5 / 14 / 26 | NSS is probed by checking SX127x version register `0x42 == 0x12` |
| Ultrasonic TRIG / ECHO | 32 / 33 then 4 / 2 | Startup probes both pairs; ECHO must be ≤ 3.3 V |
| GPS UART1 RX / TX | 16 / 17 | ESP32 RX ← GPS TX; ESP32 TX → GPS RX |
| Battery ADC / safe LED | 34 / 25 | GPIO 34 is input-only; keep GPIO 2 clear for alternate ECHO |

The pin pairs are alternatives, not simultaneous connections. Verify board
silkscreen, module pinout, logic voltage, common ground, and wiring continuity
before powering the assembly. Measure the battery divider output at GPIO 34
before connecting it to the ESP32.

## Telemetry and binary packet (42 bytes)

All fields are packed, with multi-byte integers in the ESP32's little-endian
representation. The CRC covers the first 40 bytes.

| Byte offset | Size | Field | Encoding / meaning |
|---:|---:|---|---|
| 0 | 1 | `magic` | `0xA5` |
| 1 | 1 | `version` | `0x01` |
| 2 | 1 | `pkt_type` | telemetry `0x01` |
| 3 | 1 | `src_id` | originating node |
| 4 | 1 | `last_hop_id` | most recent forwarder |
| 5 | 1 | `hop_count` | relay count |
| 6 | 1 | `ttl` | initialized to 3; decremented on relay |
| 7 | 1 | `alert_level` | normal 0, warning 1, critical 2, sensor error 3 |
| 8 | 4 | `seq` | source sequence number |
| 12 | 2 | `fault_mask` | bits below |
| 14 | 2 | `vbat_mv` | ADC millivolts × 2 (divider assumption) |
| 16 | 2 | `dist_mm` | millimetres; `-1` means unavailable |
| 18 | 2 | `stage_mm` | millimetres; `-1` means unavailable |
| 20 | 2 | `rate_mm_min` | mm/min; `INT16_MIN` means unavailable |
| 22 | 2 | `temp_c_x10` | °C × 10; `INT16_MIN` means unavailable |
| 24 | 2 | `press_pa_div10` | hPa × 10; zero means unavailable |
| 26 | 2 | `tilt_deg_x10` | degrees × 10; `UINT16_MAX` means unavailable |
| 28 | 2 | `motion_mg` | acceleration-magnitude deviation in mg; `UINT16_MAX` unavailable |
| 30 | 4 | `lat_e7` | latitude × 10⁷; zeroed without GPS fix |
| 34 | 4 | `lon_e7` | longitude × 10⁷; zeroed without GPS fix |
| 38 | 1 | `sats` | satellite count |
| 39 | 1 | `gps_valid` | 1 for valid recent location, otherwise 0 |
| 40 | 2 | `crc16` | CRC-16/CCITT polynomial `0x1021`, initial value `0xFFFF`, no reflection |

Fault bits: ultrasonic `0x01`, IMU `0x02`, barometer `0x04`, GPS `0x08`, LoRa
`0x10`. Sensor errors are reported as data; no GPS fix indoors is expected and
does not block telemetry. The sonar retains a recent valid sample for up to
three consecutive misses; after that, stage is unavailable and the fault bit
is set. Stage is `max(0, sensor_height_cm - distance_cm)`. Defaults are height
100 cm, warning 50 cm, critical 70 cm: measure and replace these for the site.

The gateway JSON bridge emits `event: "rx_telemetry"` with node/hop/sequence,
RSSI/SNR, sensor values, fault mask, alert, battery, and GPS fields. It is
newline-delimited JSON on USB serial (115200 baud).
Sequence-gap PDR is inferred at the receiver, not measured with acknowledgments.
NVS reserves sequence numbers in blocks of 32 to avoid reuse after resets; an
abrupt restart can leave unused reserved numbers, so those holes may be counted
as losses and make PDR conservative.

## FADCR routing model

For each candidate route, normalize radio quality from RSSI and SNR:

```text
q_rssi = clamp((RSSI_dBm + 120) / 80, 0, 1)
q_snr  = clamp((SNR_dB + 20) / 30, 0, 1)
q_link = 0.65 q_rssi + 0.35 q_snr
```

The route score is the weighted mean link penalty plus relay energy and hop
penalties:

```text
C = 0.45 mean(1 - q_link)
  + 0.20 mean(1 - residual_relay_battery_fraction)
  + 0.20 (hops / 8)
  + 0.15 (alert_priority × hops / 8)
```

All four weights are in [0,1] and sum to 1; smaller score is preferred.
Priority is normalized from 0 (routine) to 1 (critical), so urgent packets
favor shorter paths more strongly. The benchmark enumerates simple routes in a
small synthetic graph and compares this FADCR score against fewest-hop routing.
Its probability model is illustrative, independent per edge, and seeded for
reproducibility; the result is not a measured propagation or field performance
claim. Existing `simulation/fadcr.py` also contains the digital-twin ETX route
cache/degradation model; the benchmark score is an explicitly defined
comparison model for the four requested normalized inputs.

## Radio, environmental, and fail-safe constraints

433.92 MHz is **not** a universally authorized or globally unlicensed operating
frequency. Before transmitting, confirm the applicable national regulator
(including India/WPC where relevant), permitted band/channel, device approval,
maximum conducted power and EIRP (including antenna gain and cable loss),
bandwidth, occupied spectrum, duty-cycle/airtime limits, and interference
requirements. Firmware uses a conservative 2 dBm conducted-power setting as a
prototype starting point; it is not regulatory approval and must be adjusted
only after compliance review. Keep an antenna attached, use the correct
frequency-matched antenna, and do not operate near sensitive radio services.

The buzzer/alert UI and thresholds are demonstrations, not safety warnings.
Keep an independent official forecast/warning source and human escalation
procedure. Protect electronics from water, lightning, corrosion, and
condensation; secure the mooring and antenna; use fused/protected batteries and
a chemistry-compatible charger. Validate calibration, field accuracy,
availability, and response procedures before any field trial.

## Reproducible workflow

1. Wire and inspect the hardware; verify the sonar ECHO level and battery
   divider before applying ESP32 power.
2. In PowerShell, set `$pio` and `$python` to the `.venv` executables, falling
   back to `.venv-1` if needed. Set
   `$env:PLATFORMIO_OFFLINE = "true"` before each PlatformIO invocation. Build
   all targets with `& $pio run -e buoy_01 -e buoy_02 -e gateway`.
3. Flash with
   `& $python tools\flash.py <environment> --port COMx --monitor`, after
   confirming the role/port.
4. Connect only the gateway port to `tools\gateway_logger.py --port COMx`.
   Open `tools\dashboard.py --port COMx` separately only if the logger is not
   already using that same serial port.
5. For offline UI review, run the dashboard with `--demo`. For routing
   reproduction run `& $python tools\run_fadcr_sim.py`, then
   `& $python tools\plot_benchmarks.py`. Save raw measured CSVs separately from
   synthetic routing benchmark outputs.
6. Calibrate to a fixed water datum; record site, sensor geometry, weather,
   battery, calibration, radio configuration, measurement uncertainty, and
   operational limitations with every field dataset.
