> **ARCHIVED — V0 (2026-08-12).** Obsolete system block diagram and wiring for the V0 prototype (single cell, no probe/BME280, DevKitC-1, 915 MHz-era).
> The V1 design is authoritative: `docs/hardware/` — pin map `PIN_MAPPING.md`, wiring `WIRING_DIAGRAMS.md` (incl. the Vext gate circuit, **GPIO15 HIGH = ON**), BOM `BOM_FINAL.md`.
> This file is retained only as the historical record of the V0 wiring.

# Hardware Design — Off-Grid Swarm V0 (ARCHIVED)

This directory contains hardware schematics, wiring pinouts, and bill of materials documentation for the **Off-Grid Swarm** hydrological mesh node.

---

## 1. System Block Diagram

```
                       +---------------------------------------+
                       |              Solar Panel              |
                       |                (5V-6V)                |
                       +-------------------+-------------------+
                                           |
                                           v
                       +-------------------+-------------------+
                       |         CN3152 Solar Charger          |
                       +-------------------+-------------------+
                                           |
                                           v
+-------------------+  +-------------------+-------------------+
|     MPU6050       |  |          LiFePO4 Battery              |
|   (I2C Sensor)    |  |        (18650 Cell, 3.2V)             |
+---------+---------+  +-------------------+-------------------+
          |                                |
          | I2C                            v
          |            +-------------------+-------------------+
          |            |     ESP32-S3 Microcontroller Board    |
          |            |     (DevKitC-1 with active LDO)       |
          |            +----------+--------+--------+----------+
          |                       |        |        |
          +<----------------------+        | SPI    | GPIO Output
                                           v        v
                                   +-------+--+  +--+----------+
                                   |  SX1262  |  |   Vext      |
                                   |   LoRa   |  | Power Gate  |
                                   +----------+  +-----+-------+
                                                       |
                                                       v
                                                 +-----+-------+
                                                 | JSN-SR04T   |
                                                 | (Ultrasonic)|
                                                 +-------------+
```

---

## 2. Wiring Connections Reference

### 2.1 ESP32-S3 to SX1262 LoRa module
- **NSS (CS)**: GPIO 8
- **SCK**: GPIO 9
- **MOSI**: GPIO 10
- **MISO**: GPIO 11
- **RST (Reset)**: GPIO 12
- **BUSY**: GPIO 13
- **DIO1 (IRQ)**: GPIO 14
- **VCC**: 3.3V
- **GND**: GND

### 2.2 ESP32-S3 to MPU6050 IMU
- **SDA**: GPIO 4
- **SCL**: GPIO 5
- **VCC**: Connect to Switchable Vext Rail
- **GND**: GND

### 2.3 ESP32-S3 to JSN-SR04T Ultrasonic sensor
- **Trigger**: GPIO 6
- **Echo**: GPIO 7
- **VCC**: Connect to Switchable Vext Rail (needs 5V or 3.3V depending on model. The JSN-SR04T-2.0 supports 3.0V to 5.5V operation).
- **GND**: GND

---

## 3. Power Control Gate Circuit
To avoid parasitic current draw from the MPU6050 and JSN-SR04T during sleep, a High-Side P-channel MOSFET switch is controlled by GPIO 15.

**Polarity (RESOLVED, G6): firmware is authoritative — GPIO 15 HIGH = rail ON, LOW = rail OFF.** `PowerManager::setPeripheralPower(true)` drives HIGH. A bare P-MOSFET conducts when the gate is *low*, so the gate must be driven through an inverting N-channel stage (or use a load switch with an active-high enable such as the TPS22918).

```
       3.3V (VCC)                     3.3V (VCC)
           |                              |
       +---+---+  Source              +---+---+  Source
       |       |                      |       |
      [R1]   [Q1] DMG2305 (P-MOSFET) [R3]   [Q2] 2N7002 (N-MOS inverter)
      10k     |                      100k     |
       |      |  Drain                 |      |  Drain -> Q1 Gate
       +---+--+-----> Vext rail        +---+--+----+
           |  |                            |       |
          [R2]|                            |       |
          1k  |                            |       |
           |  +------+                     |       |
        (GPIO 15)    |                     +-------+-------- Q1 Gate (via R2 1k)
                   (Q2 Gate)                            |
                                                 (GPIO 15 -> Q2 Gate)
```

Logic table (with the N-MOS inverter stage):

| GPIO 15 | Q2 (N-MOS) | Q1 (P-MOS) | Vext rail |
|---|---|---|---|
| HIGH (firmware "power on") | ON (gate pulled to GND) | ON | **Powered** |
| LOW (firmware "power off") | OFF | OFF | **Isolated** |

Vext feeds the MPU6050 and JSN-SR04T only. The SX1262 stays on the always-on 3.3 V rail and must be commanded into sleep by firmware (`RadioLib sleep()`). Verify the actual gate polarity on the bench before first power-up (see `docs/HARDWARE_INTEGRATION_GUIDE.md`, bring-up checklist) — a polarity error here either powers the sensors off or leaves them permanently drawing current.
