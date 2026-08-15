> **ARCHIVED — V0 (2026-08-12).** Obsolete: single 3200 mAh cell, 915 MHz antenna, DevKitC-1 as field MCU, ≈ $33.75/node.
> **Do not purchase from this document.** The V1 BOM (2× 3200 mAh, 865–868 MHz, ESP32-S3-WROOM-1 module, ≈ $85.50/node) is authoritative:
> `docs/hardware/02_bill_of_materials.md` (design) and `docs/hardware/BOM_FINAL.md` (ordering).

# Bill of Materials (BOM) — Off-Grid Swarm V0 (ARCHIVED)

Below is the structured bill of materials for building a single **Off-Grid Swarm** node.

| Part Name | Qty | Description & Key Specs | Vendor Suggestion | Estimated Unit Cost (USD) |
|---|---|---|---|---|
| **ESP32-S3 DevKitC-1** | 1 | Dual Core 32-bit Xtensa LX7, 240MHz, 8MB Flash, 2MB PSRAM, Wi-Fi & Bluetooth | Espressif Systems / Digikey | $4.50 |
| **SX1262 LoRa Module** | 1 | SPI Interface, 868/915 MHz, high receiver sensitivity, +22 dBm power output. (e.g. Waveshare SX1262 or Ebyte E22) | Waveshare / AliExpress | $6.00 |
| **JSN-SR04T-2.0** | 1 | Waterproof Ultrasonic Distance Sensor, 20cm - 600cm range, operates at 3.0V - 5.5V | AliExpress / Amazon | $4.00 |
| **MPU6050 Accelerometer/Gyro** | 1 | 3-Axis Gyroscope & 3-Axis Accelerometer, I2C interface, low-power mode | Adafruit / AliExpress | $2.50 |
| **LiFePO4 18650 Battery** | 1 | 3.2V Nominal Voltage, 3200mAh Capacity, high thermal stability (e.g. LiitoKala / PKCELL) | Digikey / AliExpress | $5.00 |
| **Solar Panel (6V 2W)** | 1 | Monocrystalline solar panel, high conversion efficiency, 110x136mm dimensions | AliExpress / Amazon | $4.00 |
| **CN3152 Charger IC Board** | 1 | Dedicated solar charger board specifically tuned for LiFePO4 chemistry (3.65V termination) | AliExpress | $1.50 |
| **DMG2305 P-Channel MOSFET** | 1 | SOT-23 high side switch to isolate Vext sensor rail power | Digikey / Mouser | $0.25 |
| **Resistors & Capacitors Assortment** | 1 | Resistors (10k, 1k, 100k) for dividers and gates, 10uF bypass capacitors | Standard | $0.50 |
| **IP68 ABS Junction Box** | 1 | Rugged waterproof junction box with rubber gasket, sizing ~150x100x70mm | AliExpress / Amazon | $3.50 |
| **Waterproof Cable Glands** | 2 | PG7 Cable Glands to seal wire pass-throughs for ultrasonic transducer and solar panel | AliExpress | $0.50 |
| **SMA LoRa Antenna (915MHz)** | 1 | 3dBi Omni-directional rubber duck antenna with SMA connector | AliExpress / Amazon | $1.50 |
| **Total Estimated Cost** | - | *Excludes shipping and custom PCB printing costs* | **Total Node Cost** | **~$33.75** |
