# BLOCKING_ISSUES — Error-Containment Gate Register

**Date:** 2026-08-17 · **Author:** Independent Certification Board
**Origin:** certification phases 1–9. Every error-containment gate that
tripped is recorded here with the exact blocker. Nothing was marked complete
without evidence; no placeholder work was created.

**Legend:** severity CRITICAL (stops the certification question) / HIGH
(blocks field use or a specific claim) / MEDIUM (documented limitation).

---

| ID | Severity | Phase | Blocker | Evidence | Resolution path |
|---|---|---|---|---|---|
| **B-1 (CC-1 / FA-1)** | **CRITICAL** | 1, 8 | **Security nonce reuse at the uint16 seq wrap.** The AEAD nonce's seq is 16-bit; after 65,536 TXs under one key the counter wraps → nonce reuse (keystream reuse) + all subsequent frames replay-rejected (mesh death). ≈227 d at 5-min cadence; ≈23 d in 30 s alarm. The security report's uniqueness guarantee is false at this boundary and no test covers it. | `firmware/src/mesh_security.cpp:51-55`; `firmware/src/lora_manager.cpp:35`; `firmware/src/packet_manager.h:70`; `docs/MESH_SECURITY_REPORT.md` §1 | Fix: 32-bit wire seq + 32-bit (or persisted 64-bit) nonce counter, or a key-roll policy with a documented bound; add a wrap test. |
| **B-2 (FA-3 / P1-2)** | **CRITICAL** | 5, 7 | **No PCB design package.** Zero schematic/layout/Gerber/DRL/POS files (glob-verified). `hardware/pcb/` is design inputs only (netlist XML 35 nets/114 pins + stackup + placement + fab notes + acceptance gates). `BOM_FINAL.md` row 2 is not orderable. Hardware and manufacturing packages are therefore incomplete. | `hardware/pcb/` listing; `docs/PCB_DESIGN_REPORT.md`; `docs/PCB_CERTIFICATION_REPORT.md` (MISSION INCOMPLETE) | A human engineer executes the design in KiCad/EasyEDA from the in-repo inputs; pass `hardware/pcb/design_checklist.md` gates 1–5; export Gerbers + P&P to `hardware/manufacturing/`. |
| **B-3 (FA-2 / G7)** | **HIGH (unattended)** | 2, 8 | **No watchdog.** Zero watchdog calls in `firmware/src` (grep-verified); a runtime lockup drains the battery with no recovery. `main.cpp` deep-sleep retry covers init failures only. | `grep -rniE "esp_task_wdt\|Watchdog\|wdtFeed" firmware/src` → none; `docs/DEPLOYMENT_ROADMAP.md` G7 | Add task/watchdog + reboot-on-hang (G7); needs an ESP32 task context. Not needed for bench bring-up. |
| **B-4 (FA-4 / PB-1 / P1-3)** | **HIGH** | 2, 3 | **Zero hardware-in-the-loop evidence.** Every electrical value (sleep ≤ 30 µA, TX/RX mA, solar harvest, sensitivity, divider accuracy, battery life) is estimated, not measured. Endurance claims (32 mAh/day, 200-day) are arithmetic. | `docs/POWER_BUDGET_REVIEW.md` (no [MEASURED] row); `TEST_RESULTS.md` HIL list | Build the bench node (`docs/V1_BENCH_PROTOTYPE_PLAN.md`); sleep-current measurement is the headline gate. |
| **B-5 (CC-2)** | **MEDIUM** | 1 | **Stale certification counts.** `BLOCKER_STATUS_MATRIX.md`/`REPOSITORY_CERTIFICATION.md`/`FADCR_FIRMWARE_REPORT.md`/`MANUFACTURING_READINESS.md`/`PCB_CERTIFICATION_REPORT.md` cite 27/27, 34/34, 127/127, RAM 7.5–9.4 %; measured tree = 44/44, 146/146, RAM 9.6 %/Flash 14.4 %. Docs that point to these as "current truth" resolve to stale data. | grep `docs/*.md` vs `TEST_RESULTS.md` + this session's gates | Doc sweep: refresh the counts in the certification chain (not just the banners). |
| **B-6 (CC-3)** | **MEDIUM** | 6 | **Procurement battery quantity drift.** `FINAL_PROCUREMENT_PACKAGE.md` lists 4 × 18650; the BOM builds 8 (2 parallel per node × 4 nodes). Ordering as listed under-builds by 4 cells. | `docs/FINAL_PROCUREMENT_PACKAGE.md` vs `docs/hardware/BOM_FINAL.md` row 6; `06_battery_life.md:12` | Correct the procurement quantity to 8 + bench cells. |
| **B-7** | **MEDIUM** | 3 | **Untested critical paths.** Serial provisioning parser, TelemetryManager loop end-to-end, retry journal, duty-budget refusal, nonce-wrap boundary, all HIL items — not exercised (see `TEST_CERTIFICATION.md` §2). | `docs/TEST_COVERAGE_REPORT.md` §3; `TEST_CERTIFICATION.md` | Clock-injection hook + mock serial RX; then the HIL list. |
| **B-8** | **MEDIUM** | 2 | **FreeRTOS integration absent** (Arduino superloop; `platformio.ini` `framework = arduino`). Documented as the V2 target, not shipped — recorded so "FreeRTOS integration" is not claimed. | `platformio.ini`; grep zero xTaskCreate; `docs/FIRMWARE_ARCHITECTURE.md` banner | ESP-IDF port is the documented V2 roadmap; not a V1 blocker but a stated-absent item. |

## Roll-up

- **CRITICAL: 2** — B-1 (security nonce wrap, code-level), B-2 (no PCB design).
- **HIGH: 2** — B-3 (no watchdog), B-4 (no HIL measurements).
- **MEDIUM: 4** — B-5 (stale counts), B-6 (battery qty), B-7 (untested paths), B-8 (FreeRTOS absent, documented).

## Gate disposition

| Phase gate | Verdict | Trip |
|---|---|---|
| P1 contradictions | STOP | CC-1, CC-2, CC-3, CC-6 |
| P2 firmware (build/tests) | PASS (44/44, 146/146, ESP32 SUCCESS, 3× parity) — subsystems: B-1, B-3, B-8 | B-1, B-3 |
| P3 coverage | STOP | B-1 (no wrap test), B-7 |
| P4 telemetry traceability | PASS | — |
| P5 hardware package | STOP | B-2 |
| P6 procurement | PARTIAL | B-6 |
| P7 manufacturing | STOP | B-2 |
| P8 failure analysis | STOP | B-1, B-2, B-3, B-4 |
| P9 final certificate | **NO** on 4/5 questions | see `PROTOTYPE_FABRICATION_CERTIFICATE.md` |
