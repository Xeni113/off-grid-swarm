# V3.0 Field Deployment Guide

This guide describes the V3.0 ESP32/LoRa research prototype. It is not a
certified flood-warning system; keep official warnings and human escalation
procedures independent of this mesh.

## Roles and operation

| Environment | Role | Node ID | Purpose |
|---|---:|---:|---|
| `buoy_01` | 1 | 1 | Sensor buoy and mesh relay |
| `buoy_02` | 1 | 2 | Sensor buoy and mesh relay |
| `anchor_01` | 2 | 201 | Fixed elevated relay |
| `gateway` | 0 | 0 | LoRa-to-USB JSON bridge and SOS ACK origin |
| `buoy_sim` | 1 | 1 | Hardware-free hydrology waveform for bench/UI tests |

Each production image uses a 115200-baud serial connection. The common
firmware discovers the LoRa NSS pin and sensor variants at boot, reports
sensor faults independently, and uses FADCR next-hop selection when neighbor
information is available. SOS packets are prioritized and retransmitted
until gateway acknowledgment; the gateway emits an ACK for the originating
node and sequence. Battery voltage lengthens the telemetry interval from 10 s
to 30 s below 3450 mV and 60 s below 3250 mV. The watchdog is a recovery
mechanism, not a reliability guarantee.

## Binary packet layout

V3.0 sends a packed 48-byte little-endian `SwarmPacket`. CRC-16/CCITT-FALSE
(polynomial `0x1021`, initial value `0xFFFF`, no reflection) covers bytes
0–45; the CRC is stored little-endian in bytes 46–47.

| Offset | Size | Field | Encoding |
|---:|---:|---|---|
| 0 | 1 | `magic` | `0xA5` |
| 1 | 1 | `version` | `0x03` |
| 2 | 1 | `pkt_type` | telemetry `1`, SOS `2`, ACK `3`, beacon `4` |
| 3 | 1 | `src_id` | Origin node |
| 4 | 1 | `dst_id` | `0` gateway, `0xFF` broadcast, or ACK recipient |
| 5 | 1 | `last_hop_id` | Immediate transmitter |
| 6 | 1 | `next_hop_id` | FADCR next hop; `0xFF` means broadcast/fallback |
| 7 | 1 | `hop_count` | Relays traversed |
| 8 | 1 | `ttl` | Remaining relay budget |
| 9 | 1 | `alert_level` | Normal 0, warning 1, critical 2, sensor error 3, SOS 4 |
| 10 | 4 | `seq` | Source sequence / acknowledged sequence |
| 14 | 2 | `fault_mask` | Sensor/power fault bits |
| 16 | 2 | `vbat_mv` | Battery millivolts |
| 18 | 2 | `route_cost_x100` | Firmware's normalized FADCR cost scaled by 1000 |
| 20 | 2 | `dist_mm` | Distance; `-1` unavailable |
| 22 | 2 | `stage_mm` | Water stage; `-1` unavailable |
| 24 | 2 | `rate_mm_min` | Rate of rise; `INT16_MIN` unavailable |
| 26 | 2 | `temp_c_x10` | Temperature °C × 10; `INT16_MIN` unavailable |
| 28 | 2 | `press_pa_div10` | Pressure in 0.1 hPa; zero unavailable |
| 30 | 2 | `tilt_deg_x10` | Tilt in 0.1°; `UINT16_MAX` unavailable |
| 32 | 2 | `motion_mg` | Dynamic acceleration in mg; `UINT16_MAX` unavailable |
| 34 | 4 | `lat_e7` | Latitude × 10⁷ |
| 38 | 4 | `lon_e7` | Longitude × 10⁷ |
| 42 | 1 | `sats` | GPS satellite count |
| 43 | 1 | `gps_valid` | 1 for a valid fix, otherwise 0 |
| 44 | 2 | `reserved` | Reserved; transmit as zero |
| 46 | 2 | `crc16` | CRC-16/CCITT-FALSE over bytes 0–45 |

Fault bits are ultrasonic `0x01`, IMU `0x02`, barometer `0x04`, GPS `0x08`,
LoRa `0x10`, and low battery `0x20`. No GPS fix indoors is normal and must not
be confused with loss of the other sensors.

## FADCR metric

For each candidate route the score is the weighted mean of radio, drift,
battery, and hop penalties; lower scores are preferred:

```text
q_rssi = clamp((RSSI_dBm + 120) / 80, 0, 1)
q_snr  = clamp((SNR_dB + 20) / 30, 0, 1)
q_link = 0.65*q_rssi + 0.35*q_snr
C_ij   = 0.40*link_cost + 0.25*drift_cost
       + 0.20*battery_cost + 0.15*hop_cost
```

Link cost is `1 - q_link`; buoy drift cost is normalized motion (anchors and
gateway use zero); battery cost is normalized depletion from 4150 mV to
3200 mV; hop cost is hops divided by the configured maximum. The gateway
logger/dashboard display the advertised route cost, next hop, hop count,
RSSI/SNR, and sequence-gap PDR. The seeded benchmark compares this model with
shortest-hop routing and controlled flooding; estimated metrics are
simulation outputs, not field measurements.

## Enclosure and mounting checklist

- Use an IP67-rated enclosure, correctly sized cable glands, a gasketed lid,
  strain relief, and corrosion-resistant fasteners. Validate the assembled
  enclosure against condensation and immersion before deployment.
- Keep the ESP32, LoRa board, battery, and sonar controller dry. Put the
  ultrasonic transducer downward into a rigid stilling tube open to the water
  at the bottom; prevent debris ingress without obstructing the acoustic path.
- Secure the tube vertically to a stable mount; measure its transducer datum
  above the local reference and configure `SENSOR_HEIGHT_CM` accordingly.
  Keep the sensing path free of foam, turbulence, and obstructions.
- Mount the LoRa antenna vertically and outside/above the enclosure, with a
  matching 433.92 MHz antenna connected before any transmission. Check local
  spectrum rules, power, antenna gain, and duty-cycle limits before radio use.
- Use a fused, protected battery and chemistry-compatible solar charger.
  Level-shift any 5 V sonar ECHO signal; verify the battery divider voltage
  before connecting GPIO 34. Keep GPIO 2 clear during boot.
- Bench-check every sensor, GPS fix, SOS/ACK, radio link, enclosure, mooring,
  and safe recovery procedure. Label prototype thresholds and retain official
  warnings as the authority.

## Solar and battery autonomy estimate

Estimate runtime with measured average loads, not peak-current arithmetic:

```text
usable_battery_Wh = battery_V × capacity_Ah × usable_fraction
daily_load_Wh     = average_load_W × 24
daily_solar_Wh    = panel_W × peak_sun_hours × system_efficiency
autonomy_days     = usable_battery_Wh / daily_load_Wh
```

For example, a 3.7 V, 10 Ah pack at 80% usable capacity stores 29.6 Wh. At a
measured 0.10 W average load, the nominal no-sun estimate is 12.3 days. A 3 W
panel at 4 peak-sun-hours and 65% end-to-end efficiency yields 7.8 Wh/day;
verify seasonal shade, conversion losses, temperature, radio duty cycle, and
charger limits before relying on this estimate. No battery or panel autonomy
is guaranteed by this firmware.

## Build, flash, and launch

Run these PowerShell commands from the repository root after installing
dependencies while online. PlatformIO builds below explicitly remain offline:

```powershell
$pio = if (Test-Path '.venv\Scripts\pio.exe') { '.venv\Scripts\pio.exe' } else { '.venv-1\Scripts\pio.exe' }
$python = if (Test-Path '.venv\Scripts\python.exe') { '.venv\Scripts\python.exe' } else { '.venv-1\Scripts\python.exe' }
$env:PLATFORMIO_OFFLINE = "true"
& $pio run -e buoy_01 -e buoy_02 -e anchor_01 -e gateway -e buoy_sim
```

With an ESP32 connected, choose and confirm its COM port before flashing; no
serial device is needed to build or run the host checks:

```powershell
& $python tools\flash.py buoy_01 --port COM5
& $python tools\flash.py gateway --port COM6
& $python tools\flash.py buoy_sim --port COM5
& $python tools\gateway_logger.py --port COM6
```

Run the dashboard on `http://localhost:8050`; use `--demo` for a hardware-free
multi-node simulator or pass the gateway's serial port for live radio data:

```powershell
& $python tools\dashboard.py --demo
& $python tools\dashboard.py --port COM6
```

Stop the logger before opening the same COM port in the dashboard. Reproduce
the model outputs and host tests offline:

```powershell
& $python tests\test_ground_station.py
& $python tools\run_fadcr_sim.py
& $python tools\plot_benchmarks.py
```
