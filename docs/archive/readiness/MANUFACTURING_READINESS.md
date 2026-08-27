# MANUFACTURING_READINESS — Phase 8

**Date:** 2026-08-17 · **Author:** Principal Systems Engineer
**Scope:** fabrication, assembly, procurement, and documentation readiness for **prototype** fabrication (one node — bench first, then the carrier board). Field/deployment readiness is out of scope by mission rules.

---

## 1. Readiness dimensions

| Dimension | Status | Evidence |
|---|---|---|
| **Fabrication (bench/breadboard)** | ✅ READY | Parts purchaseable (`FINAL_PROCUREMENT_PACKAGE.md` "PURCHASE IMMEDIATELY"); wiring + power path defined (`V1_BENCH_PROTOTYPE_PLAN.md`); firmware supports the full bench sensor set + FADCR routing (34/34 native, ESP32 build SUCCESS) |
| **Fabrication (carrier PCB)** | ⛔ NOT READY | **No schematic/layout/Gerbers** — P1-2 open; `PCB_DESIGN_REPORT.md`; `design_checklist.md` gates 1–5 unexecuted |
| **Assembly** | ✅ READY (to execute) | `ASSEMBLY_GUIDE_V1.md` (order, soldering, inspection, power-on, troubleshooting) + existing `ASSEMBLY_GUIDE.md` + `13_manufacturing_plan.md`; **no physical assembly has occurred** (P1-3) |
| **Procurement** | 🟡 PARTIALLY READY | Bench path complete; MS5837/BME280 gate **lifted**; carrier PCB row gated on P1-2; fleet quantity gated on G5/G14 validation (P1-3) |
| **Documentation** | ✅ COMPLETE | Requirements (`V1_PCB_REQUIREMENTS.md`), design inputs (`hardware/pcb/`), checks (`HARDWARE_VERIFICATION_REPORT.md`), assembly (`ASSEMBLY_GUIDE_V1.md`), procurement (`FINAL_PROCUREMENT_PACKAGE.md`) — all traceable |

## 2. Verdict

# **CONDITIONALLY READY FOR PROTOTYPE FABRICATION**

- **Condition 1 (bench prototype):** met **now** — the breadboard node can be fabricated and powered on immediately; it produces the P1-3 measurements and validates the frozen radio and both new drivers on real silicon.
- **Condition 2 (carrier-board prototype):** **not yet met** — fabrication is conditional on a human engineer creating the PCB design from `hardware/pcb/` design inputs and passing the six `design_checklist.md` gates, then the assembled board passing `ASSEMBLY_GUIDE_V1.md` P1–P10.

**Not claimed:** fleet fabrication (needs the carrier board + G5/G14 validation), field readiness, deployment readiness — all out of scope per mission rules.

## 3. What unlocks full "READY FOR PROTOTYPE FABRICATION"

| Step | Closes | Output |
|---|---|---|
| 1. Order the bench kit (PURCHASE IMMEDIATELY) | starts P1-3 | physical node |
| 2. Bench bring-up + sleep measurement | P1-3 (bench scope) | [MEASURED] power rows |
| 3. PCB design from design inputs + gates 1–5 | P1-2 | schematic/layout/Gerbers |
| 4. Carrier board fab + assembly + gates P1–P10 | P1-2/P1-3 (board scope) | verified first board |
| 5. Then only: fleet quantity | — | RF link + harvest validated first (G5/G14) |
