# WIRING_DIAGRAMS — Node Interconnect (build reference)

**Rev B0 · 2026-08-15 · Pins match `PIN_MAPPING.md` / `hal_interface.h`.**
Wire gauge: power ≥ 24 AWG tinned marine · signal 26–28 AWG · I2C over probe cable = shielded twisted pair, shield to buoy GND one end only.

---

## 1. Power tree

```
                 ┌────────────────────────────────────────────────┐
   SOLAR PANEL   │                                                │
  6V / 2W PET    │   ┌──────┐     ┌───────┐      ┌───────────┐    │
     + ──────────┼──►│ SS34 │────►│ 6.8V  │─────►│  CN3152    │    │
                 │   │Schott│     │ TVS   │      │  charger   │    │
     − ──────────┼──►│  GND │     │ clamp │      │  (LiFePO4) │    │
                 │   └──────┘     └───────┘      └─────┬─────┘    │
                 │                                    │ PROG=R   │
                 │        ┌───────────┐               ▼ (400 mA) │
                 │  BAT 2×LiFePO4 18650 ──► BAT+ ────► fuse       │
                 │  (parallel, spot-  │  PCM (2.5V   3A PTC       │
                 │   welded, 3.2V)    │  UVP)                     │
                 │        └─────┬─────┘                           │
                 │              ▼                                 │
                 │   ┌─────────────────────┐                      │
                 │   │  TPS61023 boost     │                      │
                 │   │  4.7µH · caps · FB  │                      │
                 │   └──────────┬──────────┘                      │
                 │              ▼                                 │
                 │        3V3_ALWAYS  ◄── feeds everything         │
                 └────────────────────────────────────────────────┘
```

**Node-internal wiring rule:** BAT+ → PCM → 3 A PTC → boost in. Panel → SS34 → 6.8 V TVS → CN3152 → BAT+. Never connect panel directly to boost.

---

## 2. ESP32-S3 ↔ SX1262 (SPI, 8-pin)

```
   ESP32-S3              SX1262 module
   ────────              ────────────
   GPIO8  ─────────────► NSS
   GPIO9  ─────────────► SCK
   GPIO10 ─────────────► MOSI
   GPIO11 ◄───────────── MISO
   GPIO12 ─────────────► NRESET
   GPIO13 ◄───────────── BUSY
   GPIO14 ◄───────────── DIO1
   3V3    ─────────────► VCC        (always-on rail; firmware commands sleep)
   GND    ─────────────► GND
```

---

## 3. I2C bus (shared: MPU6050, BME280, MS5837 probe)

```
   3V3 ──┬─ 2.2k ──┬─ 2.2k ──┐          (pull-ups at buoy end ONLY)
         │         │         │
   GPIO4 ├──────────┴─────────┼─── SDA ──► MPU6050 (0x68)
   GPIO5 ├────────────────────┼─── SCL ──► BME280 (0x77, SDO→3V3)
         │        100Ω series │           MS5837 (0x76, via probe port)
         ▼         (per line) ▼
        ┌─────────┐      ┌───────────────┐
        │ VEXT rail ├────►│ Probe port     │  4-pin: VEXT · SDA · SCL · GND
        └─────────┘      │ (500mA PTC, TVS)│  10 m shielded cable to MS5837
                         └───────────────┘
```

---

## 4. VEXT high-side gate (GPIO15, HIGH=ON — G6 resolution)

```
   3V3 ──► P-MOS DMG2305 (Q1)  Source ──► Drain ──► VEXT rail
                    │ Gate
                    │
                  1k ──► GPIO15
                    │
   3V3 ──► 100k ──► N-MOS 2N7002 (Q2) Gate      (inverter stage)
                    │ Drain → Q1 gate via 1k
                    │ Source → GND

   GPIO15 HIGH → Q2 ON → Q1 gate pulled low → P-MOS ON → VEXT powered
   GPIO15 LOW  → Q2 OFF → Q1 gate pulled high → P-MOS OFF → VEXT isolated
```

> **Polarity error = sensors never power on (or never sleep).** Verify with DMM before connecting sensors (see `hardware/archive/README_V0.md` §3).

---

## 5. Ultrasonic (JSN-SR04T-2.0)

```
   ESP32-S3            JSN-SR04T-2.0
   GPIO6 ────────────► TRIG     (VEXT rail)
   GPIO7 ◄──────────── ECHO     (VEXT rail)
   VEXT ─────────────► VCC      (3.0–5.5 V variant OK at 3.3 V)
   GND  ─────────────► GND
   ⚠ ECHO must measure ≤ 3.3 V — add divider if variant echoes 5 V
```

---

## 6. ADC dividers

```
   BAT+ ──► R1 100k ──┬──► GPIO2    (battery, FSR 6.2 V)
                      R2 100k
                       │
                      GND

   PANEL+ ─► R1 200k ─┬──► GPIO1    (solar, FSR 9.3 V — ratio 2:1, MANDATORY)
                      R2 100k
                       │
                      GND
```

Add 100 nF filter cap at each ADC pin. 1 MΩ-class resistors are fine (same ratio, less leakage) — never change the ratio.

---

## 7. V1.1 asset-protection add-ons (optional)

```
   GPIO16 ──► reed switch ──► GND      (INPUT_PULLUP; LOW = lid closed)
   3V3 ──► LED ──► 330R ──► GPIO18     (recovery strobe)
   3V3 ──► buzzer+ ──► buzzer− ──► N-MOS drain
                                gate ← GPIO21, source → GND
   GPIO47 ◄── GPS TX   GPIO48 ──► GPS RX   (UART1, 9600 NMEA)
```

---

## 8. Quick continuity smoke (before power)

1. 3V3 rail → no short to GND (DMM, > 10 kΩ expected).
2. BAT+ → fuse → boost in: continuity.
3. GPIO15 → Q2 gate: continuity; Q1 gate to 3V3 through 100 k: continuity.
4. SPI pins 8–14 map 1:1 (check twice — one swap = dead radio).
5. I2C SDA/SCL: continuity to all three sensor boards; pull-ups present; no accidental pull-up at probe far end.
