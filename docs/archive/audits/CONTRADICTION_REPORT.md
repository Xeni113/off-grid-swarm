# CONTRADICTION REPORT — Off-Grid Swarm

**Auditor:** Lead Systems Engineer / Independent Technical Auditor
**Date:** 2026-08-16
**Method:** cross-file grep + code reads; every entry below cites both sources and was verified in the working tree.

---

## C1 · Hop budget: protocol says 8, code constant says 8, runtime is 5, sim is 5

- **Source A:** `docs/MESH_PROTOCOL.md` §2 — `hop_limit` field "origin 1..8, decremented by forwarder".
- **Source B:** `firmware/src/packet_manager.h` — `constexpr uint16_t MESH_MAX_HOPS = 8; // must match mesh hop budget` (defined, **never used**).
- **Source C:** `firmware/src/lora_manager.cpp` — `if (packet.hops >= 5) { … Max hop count exceeded (>= 5) }` (hardcoded **5**).
- **Source D:** `simulation/mesh_simulator.py` — `MAX_HOPS = 5`.
- **Source E:** `docs/architecture.md` §3.2 — "If `hops >= 5`, the packet is dropped".
- **Impact:** runtime behavior everywhere is 5 hops; the 8-hop protocol design and the unused `MESH_MAX_HOPS=8` constant mislead (e.g., ring topologies at depth 6 in the stress report are "within budget" only under the doc's 8, not the code's 5).
- **Resolution (performed):** constant aligned to the implemented value (`MESH_MAX_HOPS = 5`), `lora_manager.cpp` now uses the constant; `MESH_PROTOCOL.md` flagged as target design (its 8-hop, binary, ACK-based V1 protocol is not the shipped Arduino JSON flood protocol — see C2).

## C2 · MESH_PROTOCOL.md describes a protocol the firmware does not implement

- **Source A:** `docs/MESH_PROTOCOL.md` §1 — "V1 uses authenticated compact binary frames… There is no uncontrolled flood broadcast." §4 requires CAD/CSMA, hop-by-hop ACKs, retries, AES-CMAC MIC, counter checkpointing.
- **Source B:** `firmware/src/lora_manager.cpp` + `packet_manager.cpp` — JSON frames over RadioLib `transmit()`, no MIC/auth, no CAD, no ACK, no replay cache, broadcast flood.
- **Source C:** `research/protocol_evaluation.md` — documents the *chosen* flood-with-dedup JSON design (matches firmware).
- **Source D:** `docs/FIRMWARE_ARCHITECTURE.md` §1 — "FreeRTOS/ESP-IDF. This is the normative V1 design. Existing Arduino JSON mesh code is a prototype and must not be extended for V1" — while `platformio.ini` builds the Arduino prototype and no ESP-IDF target exists.
- **Impact:** a reader following MESH_PROTOCOL expects binary authenticated frames, CAD/ACK routing, OTA, and FADCR-style route ads; the shipped node does none of these. The "V1" label on MESH_PROTOCOL/FIRMWARE_ARCHITECTURE is false as-implemented.
- **Resolution (performed):** both documents flagged as **target design (V2/ESP-IDF)**, not V1 as-shipped.

## C3 · G12 band decision: resolved in code, still "open" in the deployment roadmap

- **Source A:** `firmware/src/config_manager.cpp` — `_config.loraFrequency = 865.5f` (default); `docs/ENGINEERING_MATURITY_REPORT.md` — "G12 … RESOLVED 2026-08-15"; `docs/V1_HARDWARE_ARCHITECTURE.md` — "G12 RESOLVED".
- **Source B:** `docs/DEPLOYMENT_ROADMAP.md` — G12 row still reads "Radio band decision (915 vs 865–867 MHz for India) … 0.5–1 d decision" (open); line 116 lists "865 MHz band change" as excluded-from-critical-path.
- **Impact:** a planner reads the band as undecided when the code and BOM already ship 865.5 MHz / 865–868 MHz.
- **Resolution (performed):** roadmap G12 row marked RESOLVED with pointer to the code/BOM.

## C4 · Zero-solar endurance: "175–200 days" is not derivable

- **Source A:** `docs/hardware/README.md` ("Zero-solar reserve ≈ 175–200 days (derated ≈ 5–6 months)"); `docs/hardware/01_final_hardware_architecture.md` ("≈ 175–200 days zero-solar").
- **Source B:** `docs/hardware/06_battery_life.md` — 200 days nominal (6400/32) / **153 days derated** (4910/32); `docs/HARDWARE_GO_NO_GO_REPORT.md` — "200 days nominal / 153 derated".
- **Impact:** 175 is not derivable from any sizing math; "derated ≈ 5–6 months" misstates 5.1 months.
- **Resolution (performed):** both A files corrected to "≈ 153 days derated / ≈ 200 nominal" with the explicit caveat that the 6-month mandate requires the solar chain (matches C-files).

## C5 · Sleep current: docs disagree, and code cannot meet either number (radio never slept)

- **Source A:** `docs/architecture.md` §2.2 — deep sleep ≈ 15 µA; `simulation/mesh_simulator.py` — `SLEEP_COST_MAH_PER_MIN = 0.00025` (15 µA).
- **Source B:** `docs/POWER_MANAGEMENT.md`, `docs/HARDWARE_INTEGRATION_GUIDE.md` — "target ≤ 30 µA; the 15 µA repo figure is a target, not an acceptance result".
- **Source C (code):** no `sleep()` is ever called on the SX1262 (grep 0 matches); the radio sits on the always-on 3V3 rail in RX mode (`startReceive()`) across `esp_deep_sleep_start()`. Real sleep current would be ~5–6 mA (SX1262 RX) + MCU/boost — an order of magnitude above either number.
- **Impact:** the 32 mAh/day / 200-day endurance budget is invalid until the radio is commanded to sleep and measured. This is a P1 engineering risk, not just a doc mismatch.
- **Resolution (performed):** `LoRaManager::sleep()` added and invoked before deep sleep (G10, documented requirement); measurement remains a HIL item — see risk register P1-2.

## C6 · ADC divider values: ratios agree, resistor values differ across docs

- **Source A:** `docs/HARDWARE_INTEGRATION_GUIDE.md` §1.3 — battery 100 kΩ/100 kΩ, solar 200 kΩ/100 kΩ.
- **Source B:** `docs/hardware/02_bill_of_materials.md` #13 + `PIN_MAPPING.md` + `03_pcb_block_diagram.md` — 1 MΩ-class set (same ratios).
- **Impact:** low — ratios (1:1 battery FSR 6.2 V, 2:1 solar FSR 9.3 V) are firmware-locked and consistent; only leakage-vs-noise trade differs.
- **Resolution (performed):** HIG §1.3 updated to 1 MΩ-class with the same-ratio note (PIN_MAPPING's "doc conflict resolved" note about `03_pcb_block_diagram.md` printing 1:1 solar is now stale — that doc already shows 2:1).

## C7 · "13-pin HAL map (unchanged)" vs 19 pins in `hal_interface.h`

- **Source A:** `docs/V1_HARDWARE_ARCHITECTURE.md` (§4, §6.2: "the 13-pin HAL map is unchanged"); `docs/hardware/README.md` ("verified 13-pin map (unchanged)").
- **Source B:** `firmware/include/hal_interface.h` — 13 base pins **plus 6 V1.1 asset-protection pins** (16/18/21/47/48), all defined for TARGET_ESP32.
- **Impact:** low (the V1.1 pins are correctly marked optional elsewhere), but the "unchanged 13-pin" claim is factually wrong in the two flagship hardware docs.
- **Resolution (performed):** wording corrected in `V1_HARDWARE_ARCHITECTURE.md` to "13 base pins + 6 optional V1.1 pins".

## C8 · Procurement cost: BOM_FINAL header vs PROCUREMENT_GUIDE roll-up

- **Source A:** `docs/hardware/BOM_FINAL.md` — "Total hardware ≈ 4 × $85.50 + bench ≈ **$380–420**".
- **Source B:** `docs/hardware/PROCUREMENT_GUIDE.md` §5 — 4× Node A $342 + bench $77 + spares $35 ≈ **$454** base / $484 with V1.1.
- **Impact:** low (budget-range vs detailed roll-up), but the two numbers disagree and a purchaser may under-budget.
- **Resolution (performed):** BOM_FINAL header corrected to the roll-up totals.

## C9 · Test-count drift: 10 / 20 / 28 / 127 across docs

- **Sources:** `tests/README.md` (10 native) · `TEST_COVERAGE_REPORT.md` (10 native, 28 sim, RAM 6.5 %/Flash 11 %) · `TEST_RESULTS.md` (28 sim, RAM ~6.5 %/Flash ~11 %) · `simulation/README.md` (28 sim) · `SIMULATION_VALIDATION_REPORT.md` ("28 asserts" baseline) · actual fresh runs: **20 native / 127 sim / RAM 7.5 % / Flash 13.6 %**.
- **Impact:** low-to-medium; stale counts make it impossible to tell what is actually tested without re-running.
- **Resolution (performed):** all listed docs updated to actual counts; asset-protection test rows added to `TEST_COVERAGE_REPORT.md`.

## C10 · Top-level README.md is a V0-era tree

- **Source A:** `README.md` — tree lists `hardware/bill_of_materials.md` (does not exist; moved to `hardware/archive/`), `docs/architecture.md`/`roadmap.md` as the only docs, no `docs/hardware/`, no `asset_protection/`, no `fadcr.py`; firmware section omits the asset-protection modules and the native test suite count.
- **Source B:** the actual tree (see `REPOSITORY_INVENTORY.md`).
- **Impact:** a new reader following README cannot find the BOM/pin map/assembly package that the project's own hardware docs declare authoritative.
- **Resolution (performed):** README updated to the current tree and V1 pointers.

## C11 · V0-era hardware docs remain unmarked in `docs/` (not just `hardware/archive/`)

- **Source A:** `docs/architecture.md` — single 3200 mAh cell, "multi-year lifespans", 100 kΩ dividers, V0 layout (no superseded banner).
- **Source B:** V1 package (`docs/hardware/`, `BOM_FINAL.md` 2×3200 mAh, 1 MΩ-class, 6-month target).
- **Impact:** medium — `architecture.md` is cited by `HARDWARE_INTEGRATION_GUIDE.md` as matching the pin map; its energy numbers (15 µA sleep, multi-year) contradict the V1 budget.
- **Resolution (performed):** superseded banner added to `architecture.md` pointing to the V1 package (historical-doc fix; content left as V0 record).

## C12 · `SIMULATION_VALIDATION_REPORT.md` superseded claims

- **Source A:** §8 "FADCR validated standalone, not wired into sim data path" and "Baseline: 28 asserts".
- **Source B:** working tree — FADCR Phase-3 integration is present (`mesh_simulator.py` routing modes, ADV handling, failover) and `test_simulator.py` = 127 asserts; the plan (`FADCR_FORWARDING_INTEGRATION_PLAN.md`) that declared "sim not modified" has since been executed.
- **Impact:** low; the report is a dated snapshot, but its two key limitations are no longer true.
- **Resolution (performed):** banner added marking it historical + superseded by the Phase-3 integration; baseline corrected.

---

## Summary

| # | Severity | Resolved by this audit? |
|---|---|---|
| C1 hop budget 5 vs 8 | **P1** | ✅ code aligned; protocol doc flagged as target |
| C2 protocol doc ≠ firmware | **P1** | ✅ flagged as target design |
| C3 G12 open vs resolved | P2 | ✅ roadmap marked resolved |
| C4 175–200 days | P2 | ✅ corrected to 153/200 |
| C5 radio never slept | **P1** | ✅ code fix; measurement still HIL-pending |
| C6 divider values | P3 | ✅ HIG aligned to 1 MΩ-class |
| C7 "13-pin unchanged" | P3 | ✅ wording corrected |
| C8 cost roll-up | P3 | ✅ BOM_FINAL aligned to roll-up |
| C9 test counts | P2 | ✅ all docs corrected |
| C10 README stale | P2 | ✅ updated |
| C11 V0 docs unmarked | P2 | ✅ banner added |
| C12 validation report stale | P2 | ✅ banner added |
