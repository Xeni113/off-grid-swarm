# PCB_DESIGN_REPORT — Phase 4

**Date:** 2026-08-17 · **Author:** Principal Systems Engineer
**Verdict:** the **design-inputs package is complete**; the **design itself is NOT created in this repository** — and was deliberately not fabricated.

---

## 1. What exists now

`hardware/pcb/` — design-inputs package, every file traceable to repo authority:

| File | Content | Derived from |
|---|---|---|
| `README.md` | Package overview, status, hand-off | — |
| `connectivity_netlist.csv` | Net-level connectivity table (~30 nets: power, SPI, I2C, GPIO, RF, V1.1) | `hal_interface.h`, `PIN_MAPPING.md`, `03_pcb_block_diagram.md`, `BOM_FINAL.md` |
| `stackup_and_constraints.md` | 2-layer stackup, 50 Ω trace (2.8 mm @ 1.6 mm FR4 — repo-cited), clearances, SI rules | `03_pcb_block_diagram.md`, `V1_PCB_REQUIREMENTS.md` |
| `placement_plan.md` | Block map + 11 binding placement constraints | `03_pcb_block_diagram.md`, `V1_PCB_REQUIREMENTS.md`, `12_sensor_mounting.md` |
| `fab_notes.md` | Fab-drawing text, DFM, receiving inspection | `BOM_FINAL.md`, `ASSEMBLY_GUIDE.md` |
| `design_checklist.md` | The six acceptance gates as an executable checklist | `V1_PCB_REQUIREMENTS.md` §10 |

Requirements spec (already present): `docs/V1_PCB_REQUIREMENTS.md` — MCU, SX1262, power, sensors, connectors, programming/debug, antenna, waterproofing, mechanical (9 sections).

## 2. What does NOT exist (and why)

| Artifact | Status | Reason |
|---|---|---|
| Schematic (KiCad/EasyEDA source) | **[MISSING]** | No EDA tooling in this environment (verified 2026-08-17: `kicad-cli`, `kicad`, `easyeda`, `eeschema`, `pcbnew`, kicad-python — all absent). Hand-authoring KiCad s-expressions without ERC/DRC would produce an **unverifiable, non-manufacturable placeholder** — explicitly forbidden by the mission rules. |
| PCB layout / `.kicad_pcb` / `.brd` | **[MISSING]** | same |
| Gerbers / drill / BOM positions / fab drawing | **[MISSING]** | same — outputs of the design step |
| Netlist (tool format) | **[MISSING]** | the CSV in `hardware/pcb/` is the design-input netlist; the tool netlist is exported from the schematic |

## 3. Evidence for the tooling limitation

```
kicad-cli --version  → not found
where kicad          → not found
where easyeda        → not found
where eeschema       → not found
where pcbnew         → not found
python -c import kicad → fails
```
Repo-wide glob for design artifacts (`.sch .brd .kicad_pcb .kicad_sch .ger .gbr .drl .dxf .step .stp .pos`) → **0 hits** (only simulation campaign outputs match the extension union).

## 4. What this means for the freeze gate

- **P1-2 remains OPEN** (see `docs/BLOCKER_STATUS_MATRIX.md`): the carrier PCB is the **single remaining repository-side blocker** that cannot be closed in this environment.
- The hand-off is unambiguous: a human engineer with KiCad/EasyEDA executes `connectivity_netlist.csv` + `stackup_and_constraints.md` + `placement_plan.md` against `V1_PCB_REQUIREMENTS.md`, runs the `design_checklist.md` gates, and exports the fab package. **Estimated scope for that engineer: schematic ~1 day, layout ~2–3 days, review + fab export ~1 day** (estimates are planning guidance, not measurements).
- Nothing in this report pretends the board exists. `BOM_FINAL.md` row 2 is **not orderable** until gates 1–5 pass.

## 5. DRC/verification status (forward reference)

The Phase-5 checks (`docs/HARDWARE_VERIFICATION_REPORT.md`) are specified as **requirement-coverage** items; their design-time execution (ERC/DRC) is gated on the design existing.
