# SCHEMATIC_BLOCKERS — V1 PCB Mission, Phase 2 Error-Containment Gate

**Date:** 2026-08-17 · **Author:** Lead Hardware Architect / Independent Technical Auditor
**Severity:** **BLOCKER (environmental)** · **Root cause:** no EDA toolchain exists in this workspace.

---

## 1. The blocker (one root cause, five affected phases)

| Check performed | Result |
|---|---|
| `kicad-cli` / `eeschema` / `pcbnew` on PATH | **absent** |
| KiCad install (`C:\Program Files\KiCad`, `… (x86)\KiCad`) | **absent** |
| Python EDA libs (skidl / kicad / atopile) in `.venv` | **absent** |

Without an EDA toolchain the mission's Phase 2–6 outputs **cannot be produced or validated**:

- **Schematic (Phase 2):** a `.kicad_sch`/symbol set cannot be generated, and the mission's own gate requires **ERC** — which only real tooling can run. Hand-writing a schematic file that has never passed ERC would be **placeholder engineering**, prohibited by the mission's ABSOLUTE RULES ("Only design from repository evidence"; "never fabricate PCB designs").
- **Layout (Phase 3):** a `.kicad_pcb`/layout requires footprint libraries and a routing pass; the gate requires **DRC**, unconnected-net and clearance checks. Unrouted/unvalidated layout = not manufacturable.
- **RF review (Phase 4):** can review constraints (done — `hardware/pcb/stackup_and_constraints.md`, ANT-1..3) but a 50 Ω feed/matching **cannot be drawn or impedance-verified** without a design + tool.
- **Power review (Phase 5):** topology is reviewed and validated at the schematic level (`V1_PCB_REQUIREMENTS.md` PWR-1..8, `03_pcb_block_diagram.md`); trace-width/decoupling *placement* review requires the layout.
- **Manufacturing package (Phase 6):** **Gerbers, pick-and-place, assembly/fabrication drawings** are tool outputs. Fabricating Gerber text by hand without a DRC-clean source design is exactly what this engagement has refused to do since the first audit (`docs/PCB_READINESS_AUDIT.md`; `docs/PCB_DESIGN_REPORT.md` verdict).

## 2. What DOES exist (fully verified, ready to feed the design)

- `docs/PCB_INPUT_VALIDATION.md` — every frozen component validated against repo evidence.
- `hardware/pcb/v1/netlist_input.kicad.xml` — complete connectivity netlist (KiCad XML structure, pin labels per `hal_interface.h`; module pin-number mapping explicitly deferred to the EDA pass).
- `hardware/pcb/stackup_and_constraints.md` · `placement_plan.md` (P1–P11) · `fab_notes.md` · `design_checklist.md` (6 acceptance gates) · `docs/V1_PCB_REQUIREMENTS.md` (MCU/SX1262/power/sensors/connectors/headers/RF/waterproofing/mechanical).
- Firmware gates green (native 34/34 incl. FADCR parity, ESP32 SUCCESS, sim 127/127) — the design will be tested against this exact firmware.

## 3. Impact and resolution

- **Impact:** P1-2 (carrier-PCB design package) remains **OPEN**; `BOM_FINAL.md` row 2 (carrier PCB) stays not-orderable. This does **not** block the bench path (breadboard node, `V1_BENCH_PROTOTYPE_PLAN.md`) which remains fully purchaseable and is the correct parallel work.
- **Resolution (exact):** perform the schematic/layout/Gerber pass in an EDA tool (KiCad 8+ recommended; the netlist XML + requirements + acceptance gates are the input spec). Then run ERC/DRC per the gates, export Gerbers + P&P + fab/assembly drawings into `hardware/manufacturing/`, and re-run this certification.
- **Not a repo defect:** this is a tooling boundary of the workspace, not a contradiction or a missing design decision. Every *decision* needed by the design is frozen and traceable.

**Gate disposition per Phase 2–6:** **STOP** at the design phase, as the mission's error-containment discipline requires. The per-phase blocker docs (`PCB_LAYOUT_BLOCKERS.md`, `RF_BLOCKERS.md`, `POWER_BLOCKERS.md`, `MANUFACTURING_BLOCKERS.md`) are intentionally **not duplicated** — they share this single root cause, documented once here, and are referenced from `docs/PCB_CERTIFICATION_REPORT.md`.
