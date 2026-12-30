# Riverbank Calibration and Demo Runbook

This checklist is for supervised bench/field demonstrations of the V3.0
research prototype. It is **not** a certified flood-warning procedure.
Calibrate against a surveyed reference and keep official warnings independent.

## 1. JSN-SR04T datum and blind-zone check

- [ ] Secure the sensor vertically above a calm, unobstructed target or water
  surface. Measure from the transducer face to the site datum; configure that
  height as `SENSOR_HEIGHT_CM`. Stage is calculated as height minus measured
  distance.
- [ ] Confirm the installation’s minimum usable range. Treat **25 cm as a
  blind-zone guard**: do not rely on targets closer than 25 cm. Check a target
  at or inside the guard for rejected/unstable readings, then compare stable
  readings at several known distances beyond 25 cm (for example 30, 50, and
  75 cm).
- [ ] Repeat each reference distance and record the median, sensor mode,
  mounting geometry, datum, temperature, and any missed/invalid readings.
  Keep foam, splashes, the stilling-tube wall, and obstructions out of the
  acoustic path.
- [ ] Calculate expected stage from the measured datum. Do not adopt the
  default 50 cm warning / 70 cm critical values without site review.

## 2. MPU-6050 level zero and capsize threshold

- [ ] Mount the buoy electronics in their final orientation on a stable,
  level surface. Verify I²C detection at `0x68` or `0x69`.
- [ ] Record the stationary baseline tilt and wave/motion output; re-level the
  enclosure if the resting orientation is not neutral. Treat calibration
  offsets as measured site/setup data, not as a substitute for the independent
  capsize check.
- [ ] Confirm the configured capsize/tilt alarm threshold is **75°**. Slowly
  tilt the assembly in a controlled bench test, verify alert behavior, then
  restore and verify the level baseline. Secure loose batteries and wiring
  before any movement test.

## 3. NEO-6M cold-start sky-view lock

- [ ] Place the antenna/module outdoors with an unobstructed view of the sky;
  confirm common ground, UART1 wiring (GPS TX → ESP32 RX16; ESP32 TX17 → GPS
  RX), and 9600-baud configuration.
- [ ] Power from a cold start and allow the receiver time to acquire. Record
  time-to-first-fix, satellite count, reported coordinates, and any dropouts.
  Require a valid, stable fix before treating coordinates as location evidence.
- [ ] If there is no fix, distinguish “NMEA bytes received” from “valid fix”;
  inspect power, antenna placement, and UART wiring. Indoor no-fix is not
  evidence that ultrasonic, IMU, or barometer sensors are faulty.

## 4. Two-board live demo: BUOY_01 + GATEWAY_01

- [ ] Confirm matching antennas are connected and the gateway is powered
  first. Identify each board’s COM port; never guess or share a serial port
  between logger and dashboard.
- [ ] From the repository root, flash the roles (replace `COM5`/`COM6` with
  the ports actually confirmed):

  ```powershell
  .\.venv\Scripts\python.exe tools\flash.py gateway --port COM6
  .\.venv\Scripts\python.exe tools\flash.py buoy_01 --port COM5
  ```

- [ ] Connect the gateway to the dashboard at 115200 baud and open
  `http://localhost:8050`:

  ```powershell
  .\.venv\Scripts\python.exe tools\dashboard.py --port COM6
  ```

- [ ] Verify a gateway boot/telemetry stream, node ID 1, changing sequence,
  stage/rate fields, RSSI/SNR, battery, and sensor-health badges. Type `sos`
  in the buoy serial console only if a separate monitor is available and the
  dashboard is not using that COM port.
- [ ] Do not start `gateway_logger.py` on COM6 while the dashboard owns COM6.
  To demonstrate without boards, run `tools\dashboard.py --demo` instead.

## 5. Three-node multi-hop demo when the third ESP32 arrives

- [ ] Assign the boards as `BUOY_01` (role 1, ID 1), `ANCHOR_01` (role 2,
  ID 201), and `GATEWAY_01` (role 0, ID 0). Confirm each port and flash the
  matching environment:

  ```powershell
  .\.venv\Scripts\python.exe tools\flash.py gateway --port COM6
  .\.venv\Scripts\python.exe tools\flash.py anchor_01 --port COM7
  .\.venv\Scripts\python.exe tools\flash.py buoy_01 --port COM5
  ```

- [ ] Place the fixed anchor at a safe elevated location with clear radio
  paths to the buoy and gateway. Keep antennas vertical and connected; do not
  block, shield, or alter radio output to force a route.
- [ ] Start the dashboard on the gateway COM port. Allow beacon/neighbor
  discovery, then inspect next-hop and hop-count telemetry. A successful
  relay observation should identify anchor node 201 as the immediate last
  hop and show at least one traversed hop at the gateway.
- [ ] Exercise an SOS only under supervision and verify the relay/ACK sequence
  in the local console. Save logs with site, antenna, separation, weather,
  battery, and configuration metadata. Repeat under authorized settings;
  one successful packet is not a range or reliability result.

## Field notes

**[PROPOSED]** For a field study, log raw readings and calibration residuals,
compare stage to an independent staff gauge, estimate uncertainty, and
document datum changes and maintenance. Obtain site permissions, radio
authorization, electrical/weatherproofing review, and an emergency plan before
riverbank installation.
