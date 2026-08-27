# PROTOTYPE_FABRICATION_CERTIFICATE — Phase 9 (Final Certification)

**Date:** 2026-08-17 · **Board:** Independent Certification Board
**Evidence basis:** every gate re-run this session — native **44/44** · sim
**146/146** · ESP32-S3 build **SUCCESS, 0 warnings** (RAM 9.6 % / Flash
14.4 %) · link-adaptation parity **PASS** · FADCR parity **PASS** · security
parity **PASS** · repository scan (files + grep + glob).

---

## Verdict

| Question | Answer |
|---|---|
| Firmware Complete? | **NO** |
| Hardware Package Complete? | **NO** |
| Manufacturing Package Complete? | **NO** |
| Procurement Package Complete? | **NO** |
| Prototype Fabrication Ready? | **NO** |

**The repository is NOT certified for prototype fabrication.**

This certification does **not** claim field readiness, deployment readiness,
flood readiness, or production readiness — and it does not claim prototype
readiness either, because the exact blockers below stand.

---

## Exact blockers

1. **B-1 — Security nonce reuse at the uint16 seq wrap (CRITICAL, firmware).**
   The AEAD nonce's counter is 16-bit; after 65,536 total TXs under one key
   (≈227 d at 5-min cadence; ≈23 d in continuous alarm) the seq wraps: nonces
   repeat (keystream reuse) and all later frames are replay-rejected (mesh
   death). The security report's uniqueness guarantee is false at this
   boundary; no test covers it. (`mesh_security.cpp:51-55`,
   `lora_manager.cpp:35`, `packet_manager.h:70`.)
2. **B-2 — No PCB design package (CRITICAL, hardware + manufacturing).**
   Zero schematic/layout/Gerber/drill/POS files exist. `hardware/pcb/` is
   design **inputs** (netlist XML 35 nets / 114 pins, stackup, placement, fab
   notes, acceptance gates). `BOM_FINAL.md` row 2 (carrier PCB) is not
   orderable. (`docs/PCB_CERTIFICATION_REPORT.md` — MISSION INCOMPLETE.)
3. **B-3 — No watchdog (HIGH).** Zero watchdog calls in `firmware/src`
   (grep-verified); an unattended runtime lockup drains the battery with no
   recovery. `main.cpp` deep-sleep retry covers init failures only. (G7.)
4. **B-4 — Zero hardware-in-the-loop measurements (HIGH).** Every electrical
   value (sleep ≤ 30 µA, TX/RX mA, solar harvest, battery life) is estimated,
   never measured (PB-1/P1-3). Endurance numbers are arithmetic.
5. **B-5/B-6 — Documentation drift (MEDIUM).** Certification docs cite stale
   gate counts (27/27, 34/34, 127/127 vs measured 44/44, 146/146), and the
   procurement package lists 4 × 18650 cells when the BOM builds 8.

## Subsystem classification (certification rule)

| Subsystem | Class | Evidence |
|---|---|---|
| Routing (FADCR) | [VERIFIED] | 152-op parity PASS; 44/44 native |
| Security (AEAD) | [PARTIAL] | RFC vectors + parity PASS; **B-1 open** |
| Adaptive link | [VERIFIED] engine/integration; SF gated by design | 61-op parity PASS |
| Packet layer | [VERIFIED] | round-trip, backward compat, malformed rejection |
| Telemetry chain | [VERIFIED] | `TELEMETRY_TRACEABILITY_MATRIX.md` |
| Power management | [VERIFIED] logic / [MISSING] measurement | unit tests; no [MEASURED] values |
| Sensor stack | [VERIFIED] code / [PARTIAL] silicon | datasheet vectors; G5 bench items open |
| Config storage | [VERIFIED] (mock NVS) / [PARTIAL] (silicon) | setters/defaults/persistence tests |
| Recovery handling | [VERIFIED] code / [PARTIAL] HIL | manager tests; physical pending |
| Error handling | [PARTIAL] | fault flags + malformed rejection tested; runtime hangs untested |
| Watchdog | [MISSING] | grep-verified zero |
| FreeRTOS | [MISSING] | grep-verified zero; superloop (`platformio.ini` arduino) |
| Hardware package | [MISSING] design / [PARTIAL] inputs | no schematic/layout/Gerbers |
| Manufacturing package | [MISSING] fab outputs / [PARTIAL] docs | no Gerbers/P&P; assembly + inspection docs exist |
| Procurement package | [PARTIAL] | bench kit MPNs; PCB gated; battery qty drift |
| Simulation/twin | [VERIFIED] | 146/146 + campaigns + outputs committed |
| Contradictions | [CONTRADICTION] ×4, [UNVERIFIED CLAIM] ×1 (B-1 guarantee) | `CERTIFICATION_CONTRADICTIONS.md` |

## What IS certified (so the project moves)

- The **firmware logic stack** (routing, packet, telemetry, security math,
  adaptive link, sensors) is verified at the code level: 44/44 native,
  146/146 sim, three executable parity gates, ESP32 build with 0 warnings.
- The **bench/breadboard bring-up path is ready to START** — parts are
  orderable, wiring + checklist + power-on procedure exist, and the bench
  node is precisely the step that produces B-4's measurements and validates
  B-3's design. It must be executed with B-1 fixed first (the bench node will
  run the shipped security layer).
- The **PCB design-inputs package is complete and internally consistent**
  (netlist, stackup, placement, fab notes, acceptance gates) — one human
  engineering pass in an EDA tool, plus the B-1 fix, plus bench measurements,
  re-runs this certificate toward YES.

## Certification statement

**REPOSITORY NOT CERTIFIED FOR PROTOTYPE FABRICATION** as of 2026-08-17.
Blockers: B-1 (security seq wrap), B-2 (no PCB design), B-3 (no watchdog),
B-4 (no HIL measurements), B-5/B-6 (doc drift). No field, deployment, flood,
or production readiness is claimed or implied.
