# ASSEMBLY_GUIDE — Bench to Field Node

**Rev B0 · 2026-08-15 · Budget: first node ≈ 6–8 h total. Node 2–4 ≈ 3–4 h each (jig + familiarity).**
Sequence is deliberate: **bench rig first** (proves every interface with the DevKitC-1, before touching the carrier PCB), then carrier build, then enclosure, then mooring.

Companions: `WIRING_DIAGRAMS.md` (wire-for-wire) · `PIN_MAPPING.md` (authority) · `FIRST_POWER_ON_CHECKLIST.md` (Stage gates).

---

## Stage A — Bench rig (≈ 2 h) — proves the design

**Parts:** DevKitC-1, breadboard, SX1262, MPU6050, JSN-SR04T-2.0, BME280, jumpers, bench PSU (3.3 V, 100 mA current-limited for first boot).

1. **Wire per WIRING_DIAGRAMS §2–5** on breadboard. Use the 3.3 V pin of the DevKit for the always-on rail; skip VEXT gating for now (sensors on 3.3 V directly) — or include the §4 gate circuit now to prove polarity.
2. **Flash + boot** (`python -m platformio run -e esp32s3-devkitc-1`; upload `firmware.bin`). Confirm banner + node ID.
3. **`STATUS`** → radio OK, no FAULT_IMU, tilt ≈ 0°.
4. **I2C scan** → 0x68, 0x76, 0x77 present.
5. **Ultrasonic** → stage a known distance; verify value ±20 mm; verify ECHO ≤ 3.3 V.
6. **2-node link** → second rig (or second DevKit) confirms TX/RX + RSSI.
7. **Sleep current** → ammeter across PSU: target ≤ 30 µA after the RX window. *This is the project's most important measurement — do it here on the bench rig, not in the field.*
8. **Fault injection** → disconnect ultrasonic → `fault` bit 0x01 in payload (never "dry"). Reconnect → clears.

**Exit gate A:** checklist A green → proceed to carrier. Any failure here = fix the design now, not after enclosure potting.

---

## Stage B — Carrier PCB assembly (≈ 2–3 h) — build the real board

**Parts:** carrier PCB + stencil, SX1262, ESP32-S3-WROOM-1-N8, TPS61023 + passives, CN3152, DMG2305, 2N7002, SS34, TVS, PTCs, dividers, headers.

1. **Solder order:** (a) small passives + dividers, (b) ICs (TPS61023, CN3152) with stencil, (c) MOSFETs + TVS, (d) module (ESP32-S3, SX1262) — reflow per datasheet profiles, (e) headers/connectors by hand.
2. **Post-solder inspection:** AOI/10× loupe — bridges, lifted pads, tombstoning; check divider resistors *by DMM* (battery 1:1, solar 2:1).
3. **Bench test the bare board** (no sensors): power via battery input at 3.3 V current-limited; verify 3V3 rail present, boost output stable, no short to GND.
4. **Conformal coat** (mask connectors/USB first) — only after the bare-board test passes; coating before test hides solder faults.
5. **Flash the carrier board** — same firmware; verify same node-ID behavior.

**Exit gate B:** bare board powers, flashes, `STATUS` clean. Then solder/attach sensors onto VEXT headers.

---

## Stage C — Enclosure integration (≈ 1.5–2 h)

**Parts:** IP68 box, glands ×3, Gore vent, desiccant, panel, mast/bracket, tinned wire, dielectric grease, adhesive-lined heat-shrink.

1. **Drill glands-down** (PG9 solar, PG9 probe, PG7 antenna) — positions shaded by panel; deburr holes.
2. **Gland-mount cables:** panel + (solar), probe (10 m, shield grounded buoy-end only), antenna pigtail (SMA through bulkhead, weather boot + grease).
3. **Mount board inside** on standoffs (no metal-to-PCB contact); battery in foam cradle; USB-C port plugged when deployed.
4. **Install Gore vent** (above deck line, shaded), desiccant packs inside.
5. **Wire panel → SS34 → TVS → CN3152** per WIRING_DIAGRAMS §1 — never connect panel before confirming the 6.8 V clamp.
6. **Mount panel bracket (15–20° tilt) + antenna mast (316 SS fasteners only — no galvanic couple).**
7. **Seal + torque:** gaskets clean, torque glands per spec (overtorque cracks nylon), apply dielectric grease to connector interfaces.

**Exit gate C:** shake test (no rattles, no wire chafe on board), power-on inside sealed box, battery telemetry OK.

---

## Stage D — Float & mooring rig (≈ 1 h)

**Parts:** HDPE float, mast hardware, anchor 25–50 kg, 2 m chain leader, 20 mm PP rope, swivel, zinc anode.

1. **Deck box to float:** mast + panel bracket through deck, sealed; float foam-filled (cannot sink) — verify no water entry path around deck penetrations.
2. **Mooring rig:** anchor → chain leader (2 m, zinc anode on it) → swivel → PP rope; scope ≥ 2.5× depth. Probe lashed to the chain leader with strain relief (10–20 cm standoff from bottom).
3. **Pre-deployment water test (M0):** submerge enclosure 30 min → open: bone dry; float upright, self-righting; anchor holds at deployment site.

**Exit gate D:** M0 water test passed, node assembled, checklist in `FIRST_FIELD_TEST_CHECKLIST.md` green.

---

## 2. Time budget table

| Stage | First node | Repeat nodes | Gate |
|---|---|---|---|
| A — bench rig | 2 h | — | all interfaces proven |
| B — carrier PCB | 2–3 h | 1.5–2 h | bare board boots |
| C — enclosure | 1.5–2 h | 1–1.5 h | sealed, telemetry OK |
| D — float/mooring | 1 h | 0.75 h | M0 water test |
| **Total** | **6–8 h** | **3–4 h** | — |

**"Hours not weeks" depends on three preconditions:** (1) bench rig passed Stage A, (2) boards arrived pre-tested per receiving inspection, (3) Vext polarity verified once, documented, and never re-guessed.
