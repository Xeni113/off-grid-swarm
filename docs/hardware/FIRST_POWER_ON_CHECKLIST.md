# FIRST_POWER_ON_CHECKLIST — Bench Smoke Test

**Rev B0 · 2026-08-15 · Use with `ASSEMBLY_GUIDE.md` Stage A. Every box must be ticked before field deployment.**

> **Setup rule:** power from the bench PSU at 3.3 V, current-limited to 100 mA for the very first boot. A short then fails safe instead of killing the board.

---

## 0. Pre-power safety (2 min)

- [ ] DMM: 3V3 rail to GND > 10 kΩ (no dead short)
- [ ] Battery polarity verified: BAT+ → fuse → boost in; cells in parallel, same voltage
- [ ] Panel NOT connected yet (verify 6.8 V clamp on the bench first)
- [ ] USB-C cable is data (not charge-only)

## 1. Boot & identity (5 min)

- [ ] Power on; serial console @ 115200 prints the boot banner
- [ ] Node ID = `N` + 12 hex, **identical across resets** (eFuse-derived, persisted)
- [ ] No reset loop; deep-sleep retry path not entered on healthy boot
- [ ] `STATUS` responds and prints all fields

## 2. Power & rails (10 min)

- [ ] 3V3 always-on rail = 3.30 V ± 0.05 V (DMM)
- [ ] VEXT rail: with `SIM=0`, VEXT HIGH while sampling → rail ≈ 3.3 V; after RX window → rail = 0 V (sleep)
- [ ] **Vext polarity verified: GPIO15 HIGH = ON** (G6) — a polarity error means sensors never power
- [ ] **Sleep current ≤ 30 µA** measured across the PSU after the RX window — *the* project-critical number; log it
- [ ] ADC: battery V within ±0.05 V of DMM; solar V reads panel only when connected

## 3. Sensors (10 min)

- [ ] I2C scan: **0x68 (MPU6050) · 0x76 (MS5837) · 0x77 (BME280)** all present
- [ ] `STATUS`: no FAULT_IMU; tilt ≈ 0° flat (±3°)
- [ ] Ultrasonic: staged 500 mm target → value 500 ± 20 mm
- [ ] ECHO pin measures ≤ 3.3 V (add divider if 5 V variant)
- [ ] **Fault injection:** disconnect ultrasonic → payload carries fault bit 0x01 (never water=0 "dry"); reconnect → clears. Repeat for IMU (0x02)

## 4. Radio (10 min)

- [ ] Two nodes 1–2 m apart: both `radioOk=1`; telemetry reaches the peer with RSSI/SNR printed
- [ ] 3-node chain (BB1 → BB2 → BB3 → gateway): packet arrives with `hops` incremented per hop
- [ ] Duplicate frame sent twice → second dropped (dedup)
- [ ] `PWR=22` TX transient ≈ 120 mA
- [ ] **TX-failure path:** remove antenna → TX fails, retry logged, node stays alive (no brick)
- [ ] RSSI at 1–2 m is sane (typically −30 to −60 dBm); record as the bench baseline

## 5. Battery & charging (10 min)

- [ ] Run from LiFePO4 pack (3.2 V nominal): battery % tracks DMM ± 5 points
- [ ] ADC calibrated two-point (§1 of `SENSOR_CALIBRATION_GUIDE.md`)
- [ ] Panel in sun: `solar` mV > 0 and `charge=1` in payload
- [ ] Charging: cell voltage rises slowly with panel connected (CN3152 at ≈ 400 mA)

## 6. Endurance smoke (24 h, started same day)

- [ ] 2 nodes + serial gateway; every RX logged
- [ ] Delivery ratio > 90% per node
- [ ] No spontaneous resets; wake cadence matches energy state (5 min HEALTHY)
- [ ] VEXT confirmed off in sleep repeatedly (spot-check across the soak)

---

## Exit criteria — do not deploy unless

1. All of §0–5 ticked green on the **bench rig** (breadboard) AND the **carrier board**.
2. Sleep current ≤ 30 µA measured and logged (or documented deviation + mitigation).
3. 24 h soak (§6) delivery > 90%.
4. Fault-injection results recorded in `field-tests/test_log_template.md`.

**Failure guide:** radio dead → recheck SPI wiring 8–14 first (one swap = dead radio). No boot → check 3V3 rail and EN strap. Sensors all absent → check VEXT polarity first, I2C pull-ups second. Record every failure mode you hit — it is free field insurance.
