# OFF-GRID SWARM V0.1 — ESP32-WROOM + RA-02

## Build targets
- `buoy`: upload to the buoy ESP32 (NODE_ROLE=1)
- `gateway`: upload to the receiver ESP32 (NODE_ROLE=0)

## Wiring assumed by this firmware

| Device | Signal | ESP32 GPIO |
|---|---|---:|
| RA-02 | SCK | 18 |
| RA-02 | MISO | 19 |
| RA-02 | MOSI | 23 |
| RA-02 | NSS/CS | 27 |
| RA-02 | RESET | 14 |
| RA-02 | DIO0 | 26 |
| BMP280 + MPU6050 | SDA | 21 |
| BMP280 + MPU6050 | SCL | 22 |
| JSN-SR04T | TRIG | 32 |
| JSN-SR04T | ECHO | 33 |
| NEO-7M | GPS TX -> ESP RX | 16 |
| NEO-7M | GPS RX <- ESP TX | 17 |

Power/I/O:
- RA-02 is a 3.3V device. Do not apply 5V to its supply or SPI pins.
- ESP32 GPIOs are not 5V tolerant. JSN-SR04T ECHO must be reduced to a safe 3.3V logic level.
- All modules need a common ground.
- Keep the RA-02 antenna attached before any transmission.
- Do not immerse the electronics or exposed boards.

## Build and upload (VS Code / PlatformIO)
1. Open this folder in VS Code with PlatformIO installed.
2. Connect the buoy ESP32.
3. Select environment `buoy`, then Build and Upload.
4. Connect the second ESP32.
5. Select environment `gateway`, then Build and Upload.
6. Open both Serial Monitors at 115200 baud.
7. Gateway should print received telemetry and RSSI/SNR.

CLI:
```powershell
pio run -e buoy
pio run -e buoy -t upload
pio device monitor -b 115200

pio run -e gateway
pio run -e gateway -t upload
pio device monitor -b 115200
```

## Calibration you MUST do
`SENSOR_HEIGHT_CM` in `src/main.cpp` is a placeholder of 100 cm.
Measure the vertical distance from the JSN transducer face to your chosen zero-stage datum and replace it.
The warning/critical thresholds are demonstration values only. They are not validated flood thresholds.

## Implemented in V0.1
- JSN-SR04T distance sampling (median of up to 3 readings)
- Water-stage calculation relative to configured sensor datum
- BMP280 temperature and pressure
- MPU6050 tilt and acceleration-magnitude deviation
- NEO-7M NMEA GPS parsing
- SX1278 LoRa packet transmit/receive
- Packet version, node ID, sequence, fault mask, RSSI and SNR
- Demo warning/critical classification

## Not yet implemented / not to be claimed
- Multi-hop mesh forwarding, FADCR route selection, route advertisements
- Authenticated encryption and replay protection
- Acknowledged/retried delivery protocol
- Solar/battery ADC telemetry (voltage-divider values and wiring must be confirmed)
- Deep sleep and measured low-power management
- Cloud/dashboard integration
- Validated hydrological flood thresholds or operational flood warnings

This release is a hardware bring-up and two-node telemetry baseline. Bench-test and validate each sensor before water testing.
