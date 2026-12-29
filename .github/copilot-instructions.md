# Off-Grid Swarm (Buoy-Bots) — Agent Rules (Strict Token & Offline Discipline)

## 1. Execution & Token-Saving Rules
- **NEVER** scan, grep, or read `.venv/`, `.venv-1/`, `.pio/`, `.freebuff/`, `.continue/`, `D:\pio_offline_cache`, or `benchmarks/*.csv`.
- **Single-Pass Edits:** Read only the exact target files before editing. Apply complete edits in one pass—avoid trial-and-error loops.
- **Offline PlatformIO Only:** Always set `$env:PLATFORMIO_OFFLINE = "true"` and use `.\.venv\Scripts\pio.exe` and `.\.venv\Scripts\python.exe`.
- **Batch Shell Commands:** Combine build, test, and verification steps into a single PowerShell command with concise output.

## 2. Repository Layout
- **Repo:** `C:\Users\Asus\.gemini\antigravity\scratch\off-grid-swarm` (`Xeni113/off-grid-swarm`)
- **Firmware:** Check whether active build lives in `firmware/` (`-d firmware`) or root `platformio.ini` + `src/main.cpp`. Keep diagnostic sketches (`gps_test.cpp`, `imu_us_test.cpp`) isolated via `build_src_filter` so production builds (`buoy_01`, `buoy_02`, `gateway`) never break.
- **Ground Station & Sim:** `tools/` (`flash.py`, `gateway_logger.py`, `dashboard.py`, `plot_benchmarks.py`) and `benchmarks/`.

## 3. Verified Hardware Pin Map (`esp32dev`, `upload_speed = 115200`)
- **LoRa RA-02 SX1278 (433.92 MHz SPI):** `SCK=18, MISO=19, MOSI=23, RST=14, DIO0=26`, auto-probe `NSS=27` then `NSS=5` (`0x12` version register).
- **I2C Bus (BMP280 `0x76/0x77` + MPU-6050/6500 `0x68/0x69`):** `SDA=21, SCL=22`.
- **JSN-SR04T Ultrasonic:** Auto-probe `TRIG=32, ECHO=33` then `TRIG=4, ECHO=2`; 7-sample median + adaptive wave EMA filter (`SENSOR_HEIGHT_CM=100.0`, `WARNING=50.0`, `CRITICAL=70.0`).
- **u-blox NEO-6M GPS (UART1):** `ESP32 RX=16 <- GPS TX`, `ESP32 TX=17 -> GPS RX` (`9600` baud).
- **Battery & Safe LED:** `VBAT=34` (2x divider), `LED=25` (keep GPIO 2 free during flashing).
- **Fault Bitmask:** `0x01` Ultrasonic, `0x02` IMU, `0x04` Barometer, `0x08` GPS, `0x10` LoRa. Never halt LoRa TX when GPS is `NO_FIX` indoors.