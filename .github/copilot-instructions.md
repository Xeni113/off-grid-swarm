# Off-Grid Swarm (Buoy-Bots) — V3.0 Agent Rules (Max Credit Efficiency)

## 1. Strict Token & Offline Execution Rules
- **NEVER** scan, grep, list, or read `.venv/`, `.venv-1/`, `.pio/`, `.freebuff/`, `.continue/`, `D:\pio_offline_cache`, or `benchmarks/*.csv`.
- **Single-Pass Edits:** Read only the exact target files before editing. Write complete, clean code in one pass—never do trial-and-error loops.
- **Offline PlatformIO Always:** Set `$env:PLATFORMIO_OFFLINE = "true"` before every `pio` command. Use `.\.venv\Scripts\pio.exe` and `.\.venv\Scripts\python.exe` (fallback `.\.venv-1\Scripts\`).
- **No Hardware Connected Currently:** Do NOT wait on serial monitors or fail if `pio device list` shows zero COM ports. Verify via offline builds (`buoy_01`, `buoy_02`, `anchor_01`, `gateway`, `buoy_sim`), Python unit/API self-tests, and FADCR benchmark generation.
- **Batch Shell Calls:** Combine build + test + simulation checks into a single PowerShell execution with concise output.

## 2. Repo & Firmware Structure
- **Root (`C:\Users\Asus\.gemini\antigravity\scratch\off-grid-swarm`):** Active production `platformio.ini` + `src/main.cpp` + Python ground station in `tools/` + benchmarks in `benchmarks/`.
- **Legacy/Mirror Check:** If `firmware/` exists, keep its `platformio.ini` and `src/main.cpp` synced or cleanly delegated so both build paths stay green. Isolate diagnostic sketches (`gps_test.cpp`, `imu_us_test.cpp`) via `build_src_filter`.

## 3. Verified ESP32-WROOM-32 Hardware Pin Map (`esp32dev`, `upload_speed = 115200`)
- **LoRa RA-02 SX1278 (433.92 MHz SPI):** `SCK=18, MISO=19, MOSI=23, RST=14, DIO0=26`, auto-probe `NSS=27` then `NSS=5` (`0x12` version reg).
- **I2C Bus (BMP280 `0x76/0x77` + MPU-6050/6500 `0x68/0x69`):** `SDA=21, SCL=22`.
- **JSN-SR04T / SR04M-2 Ultrasonic:** Auto-probe `TRIG=4, ECHO=2` then `TRIG=32, ECHO=33` (+ 9600-baud UART fallback); 10-ping median + adaptive outlier EMA filter (`SENSOR_HEIGHT_CM=100.0`, `WARNING=50.0`, `CRITICAL=70.0`).
- **u-blox NEO-6M GPS (UART1):** `ESP32 RX=16 <- GPS TX`, `ESP32 TX=17 -> GPS RX` (`9600` baud).
- **Battery & Safe LED:** `VBAT=34` (2x divider), `LED=25` (keep GPIO 2 free during boot/flashing).
- **Fault Bitmask:** `0x01` US, `0x02` IMU, `0x04` BARO, `0x08` GPS, `0x10` LORA. Never mask healthy sensors as `SENSOR_ERROR` when only ultrasonic or indoor GPS is unavailable.