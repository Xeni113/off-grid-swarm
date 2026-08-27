# CERTIFICATION_CONTRADICTIONS — Phase 1 (Source-of-Truth Validation)

**Date:** 2026-08-17 · **Author:** Independent Certification Board
**Method:** repository-wide scan + fresh gate runs on 2026-08-17. Every
finding below is evidence-backed (file + line, or a command that was re-run
this session). Classification per certification rule: `[VERIFIED]` ·
`[PARTIAL]` · `[MISSING]` · `[CONTRADICTION]` · `[UNVERIFIED CLAIM]`.

**Fresh gate evidence (this session):** native **44/44 PASS** (`cd firmware
&& test\run_native_msvc.bat`) · sim **146/146 PASS** (`python
simulation/test_simulator.py`) · ESP32-S3 build **SUCCESS, 0 warnings**
(RAM 9.6 % = 31,380 B, Flash 14.4 % = 479,957 B) · link-adaptation parity
**PASS** · FADCR parity **PASS** · security parity **PASS**.

---

## 1. Contradictions (docs vs docs, docs vs code, docs vs measurement)

| # | Classification | Finding | Evidence | Disposition |
|---|---|---|---|---|
| CC-1 | **[CONTRADICTION]** | Security report claims "TX uniqueness of `seq` is guaranteed by the NVS-checkpointed monotonic sequence counter" — but the nonce's seq field is `uint16_t`, so after **65,536 total TXs under one key** the counter wraps: `seq` repeats → identical ChaCha20-Poly1305 nonce (netId ∥ FNV(origin) ∥ seq) → keystream reuse; and every post-wrap frame (`seq` < lastSeen) is replay-rejected by relays, silently killing mesh delivery. Reachable in ≈227 days at the 5-min cadence, ≈23 days in continuous 30 s alarm. Not in the report's caveats list. | `firmware/src/mesh_security.cpp:51-55` (`buildDataNonce` takes `uint16_t seq`), `firmware/src/lora_manager.cpp:35` (`_localSeqNum = (uint16_t)(checkpoint + SEQ_RESERVE_ON_BOOT)`), `firmware/src/packet_manager.h:70` (`uint16_t seq`), `docs/MESH_SECURITY_REPORT.md` §1 "TX uniqueness … guaranteed" | **Open — code-level defect.** Fix: 32-bit (or persisted-64-bit) seq in the nonce + wire, or key-roll at a documented bound. Blocks "security layer complete" claims. |
| CC-2 | **[CONTRADICTION]** | Certification docs record gate counts that no longer match the measured tree: `BLOCKER_STATUS_MATRIX.md` (27/27, 127/127, RAM 7.5 %), `REPOSITORY_CERTIFICATION.md` (34/34, 127/127, RAM 9.4 %/Flash 13.9 %), `FADCR_FIRMWARE_REPORT.md` (34/34, 127/127), `MANUFACTURING_READINESS.md` (34/34), `PCB_CERTIFICATION_REPORT.md` (34/34, 127/127), `ENGINEERING_MATURITY_REPORT.md` ("10 native unit tests", 28/28, 127/127). Measured today: native **44/44**, sim **146/146**, RAM 9.6 %/Flash 14.4 %. | grep of `docs/*.md` (27/27, 34/34, 127/127, "10 native unit tests") vs `TEST_RESULTS.md` (44/44, 146/146) and this session's gate runs | **Open — documentation drift.** `BLOCKER_STATUS_MATRIX.md`/`REPOSITORY_CERTIFICATION.md` are the docs other files point to as "current truth" (`HISTORICAL SNAPSHOT` banners) yet they are themselves stale. |
| CC-3 | **[CONTRADICTION]** | Procurement battery quantity: `FINAL_PROCUREMENT_PACKAGE.md` "PURCHASE IMMEDIATELY" lists **LiFePO4 18650 qty 4** for the bench + 4-node kit; `BOM_FINAL.md` row 6 is **qty 2 per node** (2× parallel 18650 = 6400 mAh, per `06_battery_life.md`, `01_final_hardware_architecture.md`, `WIRING_DIAGRAMS.md`). 4 nodes × 2 = **8 cells**, not 4. | `docs/FINAL_PROCUREMENT_PACKAGE.md` (qty 4) vs `docs/hardware/BOM_FINAL.md` row 6 (qty 2/node), `docs/hardware/06_battery_life.md:12` ("2 × … parallel") | **Open — procurement drift.** Ordering 4 cells yields 2 nodes' worth. Not a design defect; a quantity error. |
| CC-4 | **[PARTIAL → VERIFIED by design]** | VEXT gate polarity: `HARDWARE_SOFTWARE_GAP_ANALYSIS.md` §5 records "[VERIFIED contradiction] LOW=ON (hw sketch) vs HIGH=ON (firmware)". `HARDWARE_FREEZE_REVIEW.md` resolves it: frozen circuit is **DMG2305 P-FET + 2N7002 N-FET inverter** so GPIO15 HIGH = rail ON matches `power_manager.cpp:22`. `PIN_MAPPING.md:27,55` now state HIGH=ON. | `docs/HARDWARE_SOFTWARE_GAP_ANALYSIS.md:74` (still unmarked as resolved), `docs/HARDWARE_FREEZE_REVIEW.md:74,192`, `firmware/src/power_manager.cpp:22` | Resolved **by design selection**; bench verification (G5) still pending. Residual: gap-analysis doc not updated to say resolved. |
| CC-5 | **[CONTRADICTION]** | TVS clamp voltage: BOM row 14 says "6.8 V TVS clamp" and row 5 says "SMBJ6.0A-class"; procurement lists SMBJ6.0A for both. `08_protection_circuitry.md:14` documents "6.8 V TVS (SMBJ6.0A-class)" — the 6.0 V standoff part clamps at ≈6.7–7.4 V. | `docs/hardware/BOM_FINAL.md` rows 5/14, `docs/hardware/08_protection_circuitry.md:14` | **Not a contradiction** — same part, two descriptions; resolved by the protection doc. |
| CC-6 | **[CONTRADICTION]** | DEPLOYMENT_ROADMAP G7 describes the init-failure path as "`while(true)` brick on boot failure (`main.cpp:28-30`)". Current code deep-sleeps 30 s and retries (`main.cpp:22-26`); no hardware watchdog exists either way. | `docs/DEPLOYMENT_ROADMAP.md` G7 vs `firmware/src/main.cpp:20-27` | Partially stale description; the underlying gap (no watchdog) stands [MISSING]. |

## 2. Requirements classified (certification rule)

| Requirement | Classification | Evidence |
|---|---|---|
| Routing (FADCR) | **[VERIFIED]** | `firmware/src/fadcr_router.h` port + `lora_manager.cpp` wiring; 152-op simulator parity replay PASS; FADCR parity gate PASS (this session) |
| Security (ChaCha20-Poly1305 AEAD) | **[PARTIAL]** | RFC 8439 vectors + 39 differential cases + tamper/replay tests PASS; parity PASS — **but CC-1 (uint16 seq nonce wrap) is an open defect** |
| Adaptive link (SF/TX power) | **[VERIFIED]** (engine + integration) | 61-op sim parity PASS; 44/44 native; SF application gated by design (single-SF RX constraint — documented) |
| Packet layer | **[VERIFIED]** | Serialization round-trips, backward compat, malformed-frame rejection (44/44 native) |
| Telemetry chain | **[VERIFIED]** | `TELEMETRY_TRACEABILITY_MATRIX.md` traces every field end-to-end; `stage`/`baro`/`rh` closed (G16/G17) |
| Power management | **[VERIFIED]** logic / **[MISSING]** measurement | Energy classification + hysteresis + curve unit-tested; **zero [MEASURED] electrical values** (PB-1 open; sleep ≤ 30 µA, TX/RX mA, solar harvest all estimated) |
| Sensor stack | **[VERIFIED]** code / **[PARTIAL]** silicon | MS5837 + BME280 drivers with datasheet vectors (native); echo level-shift, I2C scan, 10 m probe cable = bench (G5) items |
| Configuration storage (NVS) | **[VERIFIED]** (mock) / **[PARTIAL]** (real NVS) | Setters + defaults + persistence via mock `Preferences`; real NVS endurance/behavior unverified on silicon |
| Recovery handling | **[VERIFIED]** code / **[PARTIAL]** HIL | Recovery/beacon/battery-recovery managers compiled + unit-tested; physical behavior pending |
| Error handling | **[PARTIAL]** | Fault flags, malformed-frame rejection, init-failure deep-sleep retry covered; many error paths (radio hang, I2C hang, brownout) untested on silicon |
| Watchdog integration | **[MISSING]** | `grep -rniE "esp_task_wdt|Watchdog|wdtFeed" firmware/src` → zero matches (only a comment); G7 open |
| FreeRTOS integration | **[MISSING]** | `grep -rniE "xTaskCreate|freertos|vTaskDelay" firmware/src` → zero matches; `platformio.ini` is `framework = arduino` (superloop). `FIRMWARE_ARCHITECTURE.md` itself banners this as the V2 target, not shipped |
| Hardware package (schematic/PCB) | **[MISSING]** | Zero `.kicad_sch`/`.kicad_pcb`/`.gbr`/`.drl`/`.pos` files anywhere (glob-verified); `hardware/pcb/` = design inputs + well-formed KiCad netlist XML (35 nets, 114 pin records) |
| Manufacturing package | **[MISSING]** (fab outputs) / **[PARTIAL]** (docs) | No Gerbers/P&P/fab drawings; assembly guide, fab-notes text, inspection checklists, power-on checklist exist |
| Procurement package | **[PARTIAL]** | Bench kit MPNs mostly verified; carrier PCB row gated (P1-2); CC-3 battery qty drift; several `[CLASS]` commodity items have no specific MPN (honestly labeled, not orderable without a brand choice) |
| Simulation / twin | **[VERIFIED]** | 146/146; campaign harness + raw outputs committed (`simulation/campaigns.py`, `simulation/output/`) |

## 3. Gate verdict

**Contradictions exist (CC-1, CC-2, CC-3, CC-6 + the open MISSING items).**
Per the Phase-1 error-containment gate the board **stops the certification
with BLOCKING_ISSUES.md**, and completes the remaining phases only to
document the exact blockers (the final certificate records the same verdict).
No placeholder work was created and no item was marked complete without
evidence.
