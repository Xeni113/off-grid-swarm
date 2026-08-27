# PCB_READINESS_AUDIT — Phase D

**Date:** 2026-08-17 · **Author:** Independent Technical Auditor
**Method:** repo-wide glob for design-tool artifacts (`.sch .brd .kicad_pcb .kicad_sch .ger .gbr .drl .dxf .step .stp .pos .zip`) + inventory of the block-diagram documentation.
**Verdict:** **[MISSING]** — the BOM orders a carrier PCB (row 2) for which **no design files exist**. Manufacturing cannot start.

---

## 1. Artifact classification

| Artifact | Present? | Evidence | Class |
|---|---|---|---|
| Schematics (any tool: KiCad/EasyEDA/Altium/SCH) | ❌ | glob `**/*.{sch,kicad_sch,…}` → 0 hits (only `simulation/output/*.json/.csv` matched the extension union — campaign outputs, not design files) | **[MISSING]** |
| PCB layout files (`.brd .kicad_pcb .pcb`) | ❌ | glob → 0 hits | **[MISSING]** |
| Gerber / drill / BOM-position exports (`.ger .gbr .drl .pos`) | ❌ | glob → 0 hits | **[MISSING]** |
| 3D / mechanical models (`.step .stp .dxf`) | ❌ | glob → 0 hits | **[MISSING]** |
| Block diagram | ⚠️ | `docs/hardware/03_pcb_block_diagram.md` — functional blocks, pin lists, rail topology, I2C addresses, RF/layout notes | **[PARTIAL]** — documentation only, not a manufacturable schematic |
| Pin authority | ✅ | `firmware/include/hal_interface.h` (13 base + 4 V1.1 pins); `docs/hardware/PIN_MAPPING.md` | **[VERIFIED]** |
| Power architecture | ✅ | `docs/hardware/04_power_architecture.md` (TPS61023, CN3152, VEXT gate, dividers, rails) | **[DOCUMENTED]** |
| Mechanical / enclosure | ✅ | `docs/hardware/11_mechanical_enclosure.md`, `12_sensor_mounting.md`, `09_waterproofing.md` | **[DOCUMENTED]** |

**Bottom line:** the repository can *specify* a board at the block level (`03_pcb_block_diagram.md` has rail topology, pin lists, I2C addresses 0x68/0x76/0x77, divider ratios, and RF notes) but contains **nothing a fab house can turn into a board**. `BOM_FINAL.md` row 2 ("Carrier PCB 2-layer ~60×40 mm ENIG + stencil, $3.00, JLCPCB/PCBWay") is therefore **not purchasable** — there is nothing to upload.

**Impact:** P1-2 (from `docs/CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md`) — the "custom carrier PCB" is the form factor for the ESP32-S3-WROOM-1 module (the frozen MCU), so the entire field-node build is blocked at this gate. The bench path (DevKitC-1 + breadboard) is **not** blocked.

---

## 2. What must exist before a PCB fab order (gate)

1. Schematic (KiCad or EasyEDA source) capturing: ESP32-S3-WROOM-1-N8, E22-900M30S (SX1262), TPS61023 + passives, CN3152, DMG2305/2N7002 VEXT gate, ADC dividers (battery 1:1 FSR 6.2 V, solar 2:1 FSR 9.3 V), SS34 + 6.8 V TVS, I2C bus (MPU6050 0x68 · MS5837 0x76 · BME280 0x77, 2.2 kΩ pull-ups, 100 Ω series), programming/debug headers, USB-C provisioning port + ESD.
2. PCB layout (2-layer, ~60×40 mm, ENIG) with the antenna-trace constraints from §5 of `V1_PCB_REQUIREMENTS.md`.
3. Fabrication outputs: Gerbers (RS-274X), drill file, BOM positions, fab drawing, stencil.
4. Review against `docs/hardware/PIN_MAPPING.md` and `hal_interface.h` (pin authority) — a checklist cross-check, not a new design.

**Phase D deliverable:** `docs/V1_PCB_REQUIREMENTS.md` (requirements only — the design itself is a downstream engineering task that this audit does not fabricate).
