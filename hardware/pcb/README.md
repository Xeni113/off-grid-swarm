# V1 Carrier PCB — Design-Inputs Package

**Status: [DESIGN INPUTS]** — this package contains everything a PCB engineer needs to execute the V1 carrier-board design **against the frozen selections**. It is **not** a schematic, layout, or Gerber package: no EDA tooling is available in this environment (verified 2026-08-17: kicad-cli/easyeda/eeschema/pcbnew all absent), and per the mission rules no placeholder design files were fabricated.

**Authority sources (all in the repo):**
- `docs/V1_PCB_REQUIREMENTS.md` — the requirements specification (9 sections + acceptance gates)
- `docs/hardware/PIN_MAPPING.md` + `firmware/include/hal_interface.h` — pin authority
- `docs/hardware/03_pcb_block_diagram.md` — block topology, rail list, RF notes
- `docs/hardware/04_power_architecture.md` — power chain, sleep budget
- `docs/hardware/BOM_FINAL.md` — parts list (row numbers referenced throughout)
- `docs/HARDWARE_FREEZE_REVIEW.md` — frozen selections (MCU = ESP32-S3-WROOM-1-N8, LoRa = Ebyte E22-900M30S, etc.)

## Contents

| File | Content |
|---|---|
| `connectivity_netlist.csv` | Every net and its connected pins (design-input netlist; the schematic must match it 1:1) |
| `stackup_and_constraints.md` | 2-layer stackup, 50 Ω trace, clearances, vias, I2C/SPI signal integrity |
| `placement_plan.md` | Component placement constraints per functional block |
| `fab_notes.md` | Manufacturing drawing text: finish, stencil, panelization, DFM, RoHS |
| `design_checklist.md` | The six acceptance gates from `V1_PCB_REQUIREMENTS.md` §10 as an executable checklist |

## Hand-off

The engineer executes: schematic in KiCad/EasyEDA → **pin-audit diff** against `connectivity_netlist.csv` and `hal_interface.h` → layout → **DRC/ERC** → Gerbers + drill + BOM positions + fab drawing → the six `design_checklist.md` gates → bench bring-up per `docs/V1_BENCH_PROTOTYPE_PLAN.md`. Only then is `BOM_FINAL.md` row 2 orderable.
