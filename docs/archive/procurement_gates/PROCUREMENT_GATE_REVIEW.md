# PROCUREMENT_GATE_REVIEW — Phase G

**Date:** 2026-08-17 · **Author:** Independent Technical Auditor
**Basis:** `docs/HARDWARE_FREEZE_REVIEW.md` (frozen selections) · `docs/hardware/BOM_FINAL.md` (ordering list + P1-1 gate) · `docs/PCB_READINESS_AUDIT.md` (P1-2 gate) · `docs/V1_BENCH_PROTOTYPE_PLAN.md` (bench order) · `docs/POWER_BUDGET_REVIEW.md` (P1-3 gate).
**Rule applied per item:** is the selection frozen, is the part usable on the bench path, and does any firmware/design gate block it?

---

## SAFE TO PURCHASE NOW

| Item | Qty | Justification |
|---|---|---|
| ESP32-S3 DevKitC-1 | 1 | Bench bring-up board; `[VERIFIED]` builds; no design dependency |
| ESP32-S3-WROOM-1-N8 module | 1–4 | Frozen selection (`HARDWARE_FREEZE_REVIEW.md` FINAL MCU); long-lead (5–14 d, `PROCUREMENT_GUIDE.md`); cheap and generic — buy now to avoid a second round. **Unused until the carrier PCB exists** (row 2). |
| Ebyte E22-900M30S (SX1262) | 1–2 | Frozen selection (C1 resolved); needed for bench radio loopback (`V1_BENCH_PROTOTYPE_PLAN.md` step 6). Buy from Ebyte store/authorized channel. |
| SMA 865–868 MHz 3 dBi whip + pigtail | 1–2 | Matches E22 SMA + MESH_PROTOCOL band; bench-usable |
| MPU6050 (GY-521) | 1–2 | Frozen; driver `[IMPLEMENTED][TESTED]`; bench-usable |
| JSN-SR04T-2.0 | 1–2 | Frozen; driver `[IMPLEMENTED][TESTED]`; bench-usable (echo-level check at G5) |
| LiFePO4 18650 3200 mAh (branded: EVE/Lishen) | 2+ | Frozen; required for the sleep-current measurement (`V1_BENCH_PROTOTYPE_PLAN.md` step 9) |
| Battery PCM + spot-weld tabs | 1 | Frozen; needed with the cells |
| Inline 3 A PTC | 2 | Frozen; bench power path |
| CN3152 charger board | 1 | Frozen; bench power-path validation (termination verify at G5) |
| TPS61023 boost breakout | 1 | Frozen; bench power-path validation |
| DMG2305 + 2N7002 + gate resistors | 1 set | Frozen; VEXT gate on breadboard |
| Resistor kit (100 k/200 k/1 M/2.2 k/100 Ω, 1 %) | 1 | Frozen divider ratios; I2C pull-ups |
| Bench rig (PSU 0–6 V 1 A, µCurrent, multimeter, breadboard, jumpers, USB-C cables) | 1 set | The P1-3 measurement instruments — the critical-path purchase |
| IP68 junction box + 3 glands + Gore vent + desiccant + conformal coat | 1 set | M0 water-test path is **independent of the electronics** (dummy-weight test) — `BOM_FINAL.md` §5 M0 |
| Fasteners, marine tinned wire, connectors, heat-shrink, strain relief | kit | Generic assembly consumables |
| **GPS module (ATGM336H/NEO-6M class)** | 0–1 | **OPTIONAL** — V1.1 add-on. Driver ships; buy with the base kit *only if* the asset-protection feature set is wanted in the first trial (`BOM_FINAL.md` §4 explicitly allows ordering with the base kit to avoid a second round). |

**Ordering quantity sanity:** 4× Node-A hardware + bench rig + 10 % spares ≈ **$454** (+ $30 GPS add-on if taken) per `BOM_FINAL.md` §1 — unchanged.

---

## PURCHASE AFTER PCB FREEZE

| Item | Why gated |
|---|---|
| **Carrier PCB (2-layer ~60×40 mm ENIG) + stencil** | **P1-2 — no schematic, layout, or Gerbers exist** (`PCB_READINESS_AUDIT.md`). Purchase only after the design passes the six acceptance gates in `V1_PCB_REQUIREMENTS.md` §10 and the bench bring-up succeeds. |
| Field-quantity ESP32-S3 modules / E22-900M30S / antennas | The parts are safe to buy (above); the *multi-unit* quantities should follow the G5 bench loopback (RSSI/SNR on the frozen module at 865–867 MHz) so a module problem costs one unit, not a fleet. |
| Remaining Node-A passives (SS34, 6.8 V TVS, SMBJ6A-class TVS pair, 4.7 µH inductor, USB-C + ESD) | Needed for the carrier board; buyable now as generic passives, but the *assembled* form requires the PCB — order with the fab batch to keep one receiving-inspection pass (`PROCUREMENT_GUIDE.md` §4). |
| 6 V/2 W PET panel field quantity | Bench/sun-sim can validate one panel now (G14 soak) — hold fleet quantity until a single panel's harvest is measured (`POWER_BUDGET_REVIEW.md` §3). |

---

## DO NOT PURCHASE YET

| Item | Blocking evidence | Gate to lift |
|---|---|---|
| ~~MS5837-30BA01 probe~~ | **GATE LIFTED 2026-08-17** — G16 driver landed (`drivers/ms5837.*`), native 27/27, ESP32 build green | now in "PURCHASE AFTER PCB FREEZE" (board-integrated) per `FINAL_PROCUREMENT_PACKAGE.md` |
| ~~BME280~~ | **GATE LIFTED 2026-08-17** — G17 driver landed (`drivers/bme280.*`) | now in "PURCHASE AFTER PCB FREEZE" per `FINAL_PROCUREMENT_PACKAGE.md` |
| Waveshare SX1262 868M HAT | Dropped by the freeze (C1 resolution — wrong form factor, PA-module selected) | none — never buy |
| V1.1 add-on kit (reed switch, LED, buzzer, GPS) | Optional feature set; **GPS is the only part of it with a named module class** and it's not V1 | buy only if asset-protection is wanted in the first trial (see SAFE NOW) |

---

## Gate status roll-up

| Gate | Status | Effect on purchase |
|---|---|---|
| Selections frozen (A3) | ✅ converged (C1 resolved) | unlocks SAFE-NOW list |
| Bench instruments + breadboard path | ✅ defined | unlocks P1-3 measurement work |
| G16/G17 drivers | ✅ `[IMPLEMENTED][TESTED]` (2026-08-17) | rows unblocked |
| PCB design package | ❌ `[MISSING]` | blocks the carrier board + full Node-A assembly |
| HIL measurements | ❌ zero physical evidence | blocks re-asserting the endurance/sleep claims, not the purchases themselves |

**Conclusion:** the bench path is **fully purchaseable today** (≈ $454 bench+kit, now **including** the MS5837 + BME280 rows — the P1-1 firmware gate lifted 2026-08-17) and is the correct first order (it produces the P1-3 measurements and validates the frozen radio before fleet quantity). The field node is **one engineering gate away**: the carrier-PCB design package (P1-2). See `docs/FINAL_PROCUREMENT_PACKAGE.md` for the MPN-level ordering list.
