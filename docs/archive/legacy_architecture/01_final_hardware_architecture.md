# 01 — Final Hardware Architecture — Off-Grid Swarm V1 Buoy Node

**Doc:** `docs/hardware/01_final_hardware_architecture.md` · **Rev A0** · **2026-08-13**
**Tags:** [VERIFIED] repo/build/datasheet · [INFERRED] derived · [PROPOSED] design choice · [UNKNOWN] no evidence
**References:** `docs/V1_HARDWARE_ARCHITECTURE.md` (rationale) · `firmware/include/hal_interface.h` (pin map) · `docs/DEPLOYMENT_ROADMAP.md` (gaps G1–G17)

---

## 1. System summary

A solar-powered, LoRa-mesh **floating buoy** that reports absolute river stage plus node-health telemetry every 5 minutes (30 s in alarm) over the 865–867 MHz license-exempt band, running unattended for 6 months through an Assam monsoon.

The single non-obvious architectural fact (developed in `docs/V1_HARDWARE_ARCHITECTURE.md` §2): **a free-floating buoy cannot measure absolute stage with a buoy-mounted ultrasonic sensor** — the buoy rides the water, so freeboard stays constant. Stage therefore comes from a **submersible pressure probe fixed at the riverbed**; the buoy-mounted sensors provide freeboard, tilt, and environmental health.

---

## 2. System block diagram

```
                     ┌──────────────────────────────┐
                     │  6 V / 2 W marine PET panel  │  (15–20° tilt, faces south,
                     │  on bracket above deck       │   shades the deck box)
                     └───────────────┬──────────────┘
                                     │  SS34 Schottky + 6.8 V TVS clamp
                                     ▼
                ┌───────────────────────────────────────────┐
                │  CN3152 LiFePO4 charger   ◄── 2 × LiFePO4 │
                │  (3.65 V term, ~400 mA)       18650 ∥     │
                │                              (PCM + 3 A   │
                │                               fuse)       │
                └──────────────┬────────────────────────────┘
                               │  2.8–3.4 V
                               ▼
                    ┌───────────────────────┐
                    │  TPS61023 boost 3.3 V │  (PFM, Iq ≈ 2 µA)
                    └──────┬────────┬───────┘
                           │always-on│ GPIO15 ──► DMG2305 ──► Vext rail
                           ▼         ▼                    (off in sleep)
            ┌──────────────────┐  ┌──────────────────────────────┐
            │ ESP32-S3-WROOM-1 │  │ JSN-SR04T   freeboard        │
            │   carrier PCB    │  │ MPU6050     tilt/wave         │
            │  SX1262 (SPI)    │  │ BME280      baro + RH         │
            │  BME280 (I2C)    │  │ MS5837-30BA01 probe (I2C,     │
            └──────┬───────────┘  │  10 m shielded cable to bed)  │
                   │              └──────────────────────────────┘
                   │  I2C: MPU6050 0x68 · MS5837 0x76 · BME280 0x77 (SDO→3V3)
                   ▼
   865–867 MHz whip ──(TVS, SMA bulkhead, weather boot)
                   │
   ── mooring line (probe cable lashed) ──► anchor + probe standoff + zinc anode
```

---

## 3. Component selection (summary — full justification/failure modes in `02_bill_of_materials.md`)

| Subsystem | Selection | Why (one line) | Alternatives considered | Status |
|---|---|---|---|---|
| MCU | **ESP32-S3-WROOM-1-N8** module on custom PCB | Firmware builds for S3 today; ~7 µA RTC sleep; RTC-GPIOs match HAL pins | DevKitC-1 (bench only), C6, original ESP32, P4 | [PROPOSED] |
| Radio | **SX1262** (Waveshare 868 M / E22-900M30S) @ **865–867 MHz**, +22 dBm | India license-exempt SRD band; ~10 dB better sensitivity than SX1276; low RX current | SX1276/1278, LoRaWAN end-device | [PROPOSED / INFERRED] |
| Power | **TPS61023 PFM boost**, single 3.3 V rail + gated Vext | 2.8–3.4 V cell → 3.3 V needs boost (LDO cannot); PFM = µA quiescent | MT3608 (rejected: mA Iq), buck-boost, direct-cell | [PROPOSED] |
| Battery | **2 × LiFePO4 18650 3200 mAh ∥** (6400 mAh) | Firmware curve + CN3152 already LiFePO4; thermal-safe; ~2000 cycles | Li-ion (thermal risk), NiMH (density) | [PROPOSED] |
| Charger | **CN3152** linear solar charger, 3.65 V | LiFePO4-tuned, 4.4–6 V input matches 6 V panel, in repo BOM | CN3791 (MPPT, +$1, upgrade path) | [VERIFIED BOM] |
| Panel | **6 V / 2 W monocrystalline, PET marine laminate** | Open-water insolation; 8–30× load margin; marine grade survives UV/moisture | 3 W (shaded sites), glass panel (rejected: cracks) | [PROPOSED] |
| Stage sensor | **MS5837-30BA01** gel-filled pressure probe at riverbed | Absolute stage independent of buoy motion; I2C, ~µA standby; no open port | 4–20 mA transmitter, radar, pole staff gauge | [PROPOSED] |
| Freeboard | **JSN-SR04T-2.0** downward ultrasonic | Reuses repo driver; overtopping/wave health | — (only waterproof ultrasonic in BOM) | [VERIFIED BOM] |
| Health | **MPU6050** (tilt) + **BME280** (baro + RH) | Reuses IMU driver; baro is *required* for stage math; RH warns of ingress | BMP280 (no RH), LSM6DS3 (cheaper IMU) | [PROPOSED] |
| Enclosure | IP68 junction box on deck, glands-down | Verified BOM item; panel shades it; glands shed water | Below-deck sealed compartment (service harder) | [PROPOSED] |
| Float | Foam-filled HDPE cylinder, ~300 mm Ø × 500 mm | Damage-tolerant, self-righting, locally fabricable | Roto-molded commercial buoy (expensive) | [PROPOSED] |
| Mooring | 25–50 kg anchor + chain leader + rope + swivel + zinc | Survives current/debris; holds probe datum fixed | Single line (twist, chafe), taut-line (yank) | [PROPOSED] |

---

## 4. Electrical interfaces (unchanged 13-pin HAL map — `hal_interface.h`)

| Bus | Pins | Devices |
|---|---|---|
| SPI (radio) | NSS 8 · SCK 9 · MOSI 10 · MISO 11 · RST 12 · BUSY 13 · DIO1 14 | SX1262 — all radio pins are RTC-GPIO for wake |
| I2C | SDA 4 · SCL 5 | MPU6050 0x68 · MS5837 0x76 · BME280 0x77 (no conflicts) |
| GPIO | TRIG 6 · ECHO 7 | JSN-SR04T |
| ADC | GPIO2 (battery, 1 MΩ divider) · GPIO1 (solar, 1 MΩ divider) | 12-bit SAR, attenuate 11 dB |
| Power gate | GPIO15 | Vext rail HIGH=ON (G6 polarity) |
| Commissioning | USB-C (native USB) | Firmware provisioning + serial telemetry on bench |

**No pin-map changes vs the verified repository HAL.**

---

## 5. RF design

| Parameter | Value | Basis |
|---|---|---|
| Frequency / modulation | 865.5 MHz · LoRa SF9 · BW 125 kHz · CR 4/5 | [PROPOSED] planning values |
| TX power | +22 dBm (~120 mA burst, 100 ms) | [INFERRED] |
| Duty cycle | ≈ 0.07 % normal / ≈ 0.7 % alarm | within SRD 1 %-class limits [INFERRED] |
| Antennas | 3 dBi whip each end, vertical on mast | [PROPOSED] |
| Link margin | ≈ 45 dB @ 1 km · ≈ 21 dB @ 5 km over open water | [INFERRED — Friis, near-free-space] |
| Antenna protection | TVS to ground at SMA + weatherproof boot | [PROPOSED] |

Water surfaces give near-free-space propagation (no canopy, clean Fresnel zone) — the pole node's "range under vegetation" concern (G14) is largely moot for buoys; still measure RSSI/SNR at deployment (G14).

---

## 6. Firmware coupling (gaps that must close for this hardware to run)

| Element | Requirement | Gap |
|---|---|---|
| ESP32 build | Two one-line fixes | G1 |
| Provisioning (node ID, datum, simulated off) | Serial/USB parser | G2 |
| Sensor errors reported, not "no flood" | Return used + flags | G4 |
| Vext polarity | HIGH=ON everywhere | G6 |
| Watchdog / reboot-on-init | Prevent silent brick | G7 |
| Cutoff + ADC calibration + 1 MΩ constants | Protect cells, honest % | G9 |
| Deep sleep wired; SX1262 commanded to sleep | Enables the 6-month budget | G10 |
| 865–867 MHz default | India band | G12 |
| Solar/charge telemetry (optional) | Log charge state | G13 |
| Range over water | RSSI/SNR at deployment | G14 |
| **MS5837 stage driver + datum math** | New buoy sensor | **G16 [IMPLEMENTED][TESTED]** 2026-08-17 — `firmware/src/drivers/ms5837.*`; `SENSOR_IMPLEMENTATION_REPORT.md` |
| **BME280 driver + baro/RH use** | Required for stage + ingress warning | **G17 [IMPLEMENTED][TESTED]** 2026-08-17 — `firmware/src/drivers/bme280.*`; `SENSOR_IMPLEMENTATION_REPORT.md` |

---

## 7. Headline numbers (single source of truth — see 04/05/06)

| Metric | Value |
|---|---|
| Sleep / active | ≤ 30 µA · 5 s @ 70 mA per 300 s cycle |
| Daily energy | ≈ 32 mAh/day |
| Pack | 6400 mAh LiFePO4 → ≈ 200 days nominal / ≈ 153 days derated zero-solar (06_battery_life.md) |
| Solar | ≈ 8–30× daily load at 1–3 PSH, 0.6 total efficiency |
| Verdict | **6-month target met with >10× margin; solar optional for ~5–6 months** |
