# P0/P1 RESOLUTION REPORT

**Date:** 2026-08-15
**Source:** `FINAL_ENGINEERING_AUDIT.md` + `CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md`
> **HISTORICAL SNAPSHOT** — gate counts herein ("20/20 native") reflect 2026-08-15. Current: native **27/27**, sim **127/127**, ESP32 build SUCCESS — see `docs/BLOCKER_STATUS_MATRIX.md` / `TEST_RESULTS.md`.
**Scope:** All P0 and P1 findings — **4/4 resolved.** No P2 items were fixed (out of scope per task rules: "Do NOT add new features / fix only verified contradictions [of P0/P1 class]"); one P2 finding gained new evidence during verification (see §6).

---

## Resolved issues

### P0-1 · Superseded V0 BOM retired — **RESOLVED**

| Field | Detail |
|---|---|
| **Original contradiction** | `hardware/bill_of_materials.md` (V0) and `hardware/README.md` (V0) remained in the repo root: single 3200 mAh cell, **915 MHz antenna**, DevKitC-1 as the field MCU, no boost/PCM/probe/BME280/vent, ≈ $33.75 — contradicting the V1 BOM (2× 3200 mAh, 865–868 MHz, ESP32-S3-WROOM-1 module, ≈ $85.50). A first-time reader could order the wrong node. |
| **Root cause** | The V1 hardware package (`docs/hardware/`, 2026-08-13) superseded V0 without retiring the V0 files; no deprecation notice existed. |
| **Files modified** | `hardware/README.md` → **replaced** with a V1 pointer stub (authoritative paths to `docs/hardware/BOM_FINAL.md`, `PIN_MAPPING.md`, `WIRING_DIAGRAMS.md`, checklists; V0 marked obsolete). `hardware/bill_of_materials.md` → **moved** to `hardware/archive/bill_of_materials_V0.md`. `hardware/README.md` (V0 content) → **moved** to `hardware/archive/README_V0.md`. Both archive files prefixed with an "ARCHIVED — V0, do not purchase" banner. Retargeted all backticked references across `docs/` + `README.md` from `hardware/README.md`/`hardware/bill_of_materials.md` to the archive paths (sed, backtick-anchored so `docs/hardware/README.md` was untouched). |
| **Verification performed** | `grep` sweep: zero remaining references to the old paths outside the archive itself and the audit documents that describe the finding. `hardware/` now contains only `README.md` (pointer) + `archive/`. |
| **Remaining risk** | LOW — historical audit docs (`TARGET_ARCHITECTURE_AUDIT.md`, `REPOSITORY_TRUTH_REPORT.md`, `HARDWARE_SOFTWARE_GAP_ANALYSIS.md`) now cite the archive path and describe V0 as past state. A reader of only the archive could still be confused; the archive banner mitigates. |

### P1-1 · Firmware default frequency 915.0 → 865.5 MHz — **RESOLVED**

| Field | Detail |
|---|---|
| **Original contradiction** | `config_manager.cpp` defaulted `loraFrequency = 915.0f`, so an un-provisioned node transmits at 915 MHz — out of the India SRD band and into a mismatched 865–868 MHz antenna. All V1 docs (`FIRMWARE_ARCHITECTURE.md`, BOM, field-trial guide) specify 865.5 MHz. |
| **Root cause** | The G12 band decision was applied to the hardware BOM and docs but never propagated to the firmware default or its tests. |
| **Files modified** | `firmware/src/config_manager.cpp:9` (`865.5f` + comment). `firmware/src/config_manager.h:19` (comment "e.g. 865.5 — V1 India band"). `firmware/test/test_native.cpp:95` (default assertion `865.5f`) and `:245` (`lora.begin(865.5f, …)`). `docs/HARDWARE_INTEGRATION_GUIDE.md` §2 step 6 (text now states default 865.5 MHz, 865–867 MHz V1 band). `docs/V1_HARDWARE_ARCHITECTURE.md` (G12 rows marked **RESOLVED**, incl. archived-antenna note). `docs/ENGINEERING_MATURITY_REPORT.md` (G12 gap row marked resolved, struck through). |
| **Verification performed** | Native suite: **20/20 PASS** (includes the updated default-frequency assertion). ESP32-S3 build: **SUCCESS**. Grep: zero `915` in firmware sources; remaining 915 hits in docs are historical descriptions of the resolution, now annotated. |
| **Remaining risk** | LOW — provisioning (`FREQ=865.5`) is still the deployment path for site-specific frequency; the default now matches the V1 normative band. |

### P1-2 · HIG GPS section contradicted shipped firmware — **RESOLVED**

| Field | Detail |
|---|---|
| **Original contradiction** | `HARDWARE_INTEGRATION_GUIDE.md` §4 stated *"GPS is not a V1 component — the firmware has no GPS driver… Do not add GPS hardware or code."* The asset-protection phase shipped `gps_interface.{h,cpp}`, NMEA parser, and a geofence manager consuming fixes, and `BOM_FINAL.md` §4 lists the GPS add-on. `ENGINEERING_MATURITY_REPORT.md` §3.8 ("no hardware or driver") was likewise stale. |
| **Root cause** | The HIG and maturity report predate the asset-protection phase; GPS hardware was intentionally absent from V1 BOM, but the *firmware driver* landed without the docs being updated. |
| **Files modified** | `docs/HARDWARE_INTEGRATION_GUIDE.md` §4 — rewritten: GPS is an optional V1.1 add-on, driver shipped (pins 47/48, UART1 @ 9600), geofence reports UNKNOWN without hardware (never falsely breaches), validation procedure for both with-GPS and without-GPS. `docs/ENGINEERING_MATURITY_REPORT.md` — GPS row and §3.8 updated to "driver shipped, hardware optional V1.1". |
| **Verification performed** | Text cross-check: HIG §4 now matches `gps_interface.h` gating behavior and `geofence_manager` UNKNOWN semantics (unit-tested in `test_native.cpp`). No document still claims the firmware lacks a GPS driver. |
| **Remaining risk** | LOW — GPS pins are marked "PROPOSED V1.1" in HAL and are not in the V1 BOM; wiring them before the add-on kit ships is a no-op (poll returns false), which is now documented. |

### P1-3 · Power threshold table contradicted firmware — **RESOLVED**

| Field | Detail |
|---|---|
| **Original contradiction** | `POWER_MANAGEMENT.md` §3 table listed HEALTHY exit `< 3.20 V` and CONSERVE exit `>= 3.15 V`; firmware (`power_manager.h` + `classifyEnergyWithHysteresis`) exits HEALTHY at `< 3.25 V` (fast drop < 3.10 → CRITICAL) and CONSERVE at `>= 3.25 V`. `ENERGY_CONSERVE_EXIT_V = 3.15f` was **dead** (never referenced). Doc also promised unimplemented behavior: "10-minute solar trend may relax CONSERVE" and "OTA only when solar is present" (V1 has no OTA). |
| **Root cause** | The doc table was written from an earlier threshold design; the constant survived a refactor that moved CONSERVE's exit to the HEALTHY threshold. |
| **Files modified** | `docs/POWER_MANAGEMENT.md` §3 — table now matches `power_manager.h` exactly (HEALTHY `< 3.25` / fast-drop note; CONSERVE `>= 3.25`; CRITICAL/GUARD unchanged and confirmed correct); OTA row → "no OTA in V1"; solar-trend-relax rule marked **not implemented in V1, V2 aspiration**. `firmware/src/power_manager.h` — removed dead `ENERGY_CONSERVE_EXIT_V`. |
| **Verification performed** | Native suite **20/20 PASS** after constant removal (no reference existed). `grep CONSERVE_EXIT` → zero hits outside the audit docs describing the finding. Doc table now matches `classifyEnergyWithHysteresis()` including the fast-drop and hysteresis transitions unit-tested at `test_native.cpp` (3.05→CRITICAL, 3.12 stays CRITICAL, 3.16→CONSERVE, 3.10 exits GUARD). |
| **Remaining risk** | LOW — one doc line (HEALTHY "< 3.20 V") was the only stale artifact; the firmware behavior was already the tested truth. |

---

## §5. Second audit — P0/P1 status check

Re-ran the audit evidence sweep after all fixes:

| Check | Result |
|---|---|
| V0 BOM retired, archive banner present, no dangling `hardware/bill_of_materials.md` / `hardware/README.md` references outside archive + audit docs | ✅ PASS |
| Firmware default = 865.5 MHz; no `915` in any firmware source; native suite 20/20; ESP32 build SUCCESS | ✅ PASS |
| HIG §4 states GPS driver shipped / hardware optional; maturity report GPS row current | ✅ PASS |
| POWER_MANAGEMENT.md table == `power_manager.h` thresholds; dead constant removed; no `CONSERVE_EXIT` references | ✅ PASS |
| **P0 remaining: 0 · P1 remaining: 0** | ✅ |

---

## §6. New evidence on an existing P2 finding (not fixed — out of scope)

During P1-1 verification, the audit's P2-1 (hop budget mismatch) gained a precise location: `firmware/src/lora_manager.cpp:111` hardcodes **`if (packet.hops >= 5)`** while `firmware/src/packet_manager.h:27` declares `MESH_MAX_HOPS = 8` and the mesh protocol spec uses hop_limit 1..8. The simulation uses `MAX_HOPS = 5`. So the *firmware itself* has an internal hop-budget contradiction (magic number vs declared constant), and the sim's 5 matches the magic number, not the constant. **Not changed** — it is a P2 item (before river testing) and outside the P0/P1 mandate. When fixed, align all three: `lora_manager.cpp:111`, `packet_manager.h` comment, and `simulation/mesh_simulator.py:17`, plus the `test_lora_mesh_deduplication` expectation that encodes `>= 5`.

---

## §7. Summary

| ID | Finding | Class | Status |
|---|---|---|---|
| P0-1 | V0 BOM/README still orderable | P0 | ✅ RESOLVED (archived + pointer) |
| P1-1 | Firmware default 915.0 MHz | P1 | ✅ RESOLVED (865.5 + tests + docs) |
| P1-2 | HIG: "no GPS driver" contradicts firmware | P1 | ✅ RESOLVED (HIG §4 + maturity report) |
| P1-3 | Power thresholds doc ≠ firmware; dead constant | P1 | ✅ RESOLVED (doc aligned, constant removed) |

**Gates:** native suite **20/20 PASS** · ESP32-S3 build **SUCCESS** · second audit **0 P0 / 0 P1 remaining**.
