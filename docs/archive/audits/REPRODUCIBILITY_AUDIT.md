# REPRODUCIBILITY AUDIT — Research & Simulation Campaigns

**Auditor:** Lead Systems Engineer / Independent Technical Auditor
**Date:** 2026-08-16
**Method:** for every report/campaign in the tree, searched for (A) campaign scripts, (B) raw datasets, (C) seeds, (D) CSV outputs, and (E) runnability. Glob for `**/*.{csv,json,seed,dat,npz}` → **0 result files** in the repo. Grep for campaign/harness scripts → **no campaign driver code** anywhere (only the reports and plans reference them).

---

## 1. Report table

| Report | Script | Dataset | Reproducible | Status |
|---|---|---|---|---|
| `docs/SIMULATION_COMPARISON_REPORT.md` (FLOOD vs FADCR, "Phase 4 campaign") | ❌ none — "the campaign harness is removed from the tree; re-running requires reconstructing it from §1" (report §7) | ❌ | ❌ | **P0 FINDING** — claims table of 7 experiments × 2 modes with no runnable artifact |
| `docs/STRESS_TEST_REPORT.md` ("Phase 5") | ❌ none — "the harness is removed from the tree" (report §8) | ❌ | ❌ | **P0 FINDING** — claims 8 stress experiments (100-node rings, 80 % loss, cascades, battery collapse) with no runnable artifact |
| `docs/SIMULATION_VALIDATION_REPORT.md` (9-scenario campaign) | ❌ scenario driver not committed (report describes "each scenario = one seeded `run_sustained`", but no scenario script exists) | ❌ | ⚠ only via manual reconstruction of §1/§4 parameters | **P0 FINDING** — report without committed scripts; baseline count also stale (28 vs actual 127) |
| `docs/RELEASE_v1.0_FREEZE.md` / `docs/FINAL_READINESS_REPORT.md` / `docs/HARDWARE_GO_NO_GO_REPORT.md` | n/a (design/audit summaries) | n/a | — | [DOCUMENTED] — they *cite* the three reports above as evidence, so they inherit the reproducibility defect |
| `docs/RESEARCH_VALIDATION_PLAN.md` | plan only | — | — | [DOCUMENTED] — no results claimed; correctly labeled a plan |
| `research/protocol_evaluation.md` | qualitative trade-off study | n/a | n/a | [DOCUMENTED] — no quantitative claims needing reproduction |
| `simulation/test_simulator.py` | in-tree, runnable | — | ✅ `python simulation/test_simulator.py` → **127/127 PASS** (re-run 2026-08-16) | [VERIFIED] — the only fully reproducible "campaign" artifact |
| `docs/AUDIT_FINAL.md`, `docs/ENGINEERING_MATURITY_REPORT.md` | cite campaign numbers (2993 collisions, 0.62–0.74 multi-hop, 7-day 98 % battery) | ❌ | ❌ | [UNVERIFIED CLAIM] — same campaign, no scripts |

---

## 2. Findings

### P0-A · Comparison report not reproducible (scripts, datasets, seeds, CSVs all absent)
- **Evidence:** `docs/SIMULATION_COMPARISON_REPORT.md` §7: *"The campaign harness is removed from the tree; re-running requires reconstructing it from §1 (or re-adding it)"*. Glob confirms no CSV/JSON/seed artifacts; grep confirms no harness file. The report is **untracked in git** (working-tree only).
- **Impact:** every headline number in the report (delivery 0.495 vs 0.433, −85–89 % channel efficiency at 50 nodes, 962 fallbacks/day, etc.) is an **unverifiable claim** until a harness reproduces it. The report is currently presented as a completed "Phase 4" campaign.

### P0-B · Stress test report not reproducible
- **Evidence:** `docs/STRESS_TEST_REPORT.md` §8: *"The harness is removed from the tree; the sim test suite (127/127) is unchanged."* No scripts/datasets/seeds/CSVs exist.
- **Impact:** 100-node ring results, failure thresholds, battery-collapse timeline, and all §3/§4/§5 conclusions are unverifiable as-committed.

### P0-C · Validation report's 9-scenario campaign not reproducible from committed code
- **Evidence:** `docs/SIMULATION_VALIDATION_REPORT.md` §1–§4 describes scenarios (288 cycles, flood_fraction=1.0, 0.05 mAh pack, 806 m chain, …) but no scenario script is committed; baseline stated as "28 asserts" while the suite actually has 127. Two of its claims are now superseded by the working tree (FADCR *is* wired into the sim data path; the 28-assert baseline is wrong).
- **Impact:** its pass/fail table (§7) cannot be re-run from the tree as-is; the "FADCR not wired" limitation note is no longer true.

### P0-D · No raw datasets, CSV outputs, or seed files exist for any campaign
- **Evidence:** glob `**/*.{csv,json,seed,dat,npz}` → 0 files (excluding vendor trees).
- **Impact:** even where a number is reproducible (test suite), no intermediate data was ever archived — no way to audit individual runs, distributions across seeds, or drift over time.

### P0-E · Prior audit docs inherit the defect
- **Evidence:** `AUDIT_FINAL.md` (gates re-run, 2993 collisions), `ENGINEERING_MATURITY_REPORT.md`, `HARDWARE_GO_NO_GO_REPORT.md`, `FINAL_READINESS_REPORT.md`, `RELEASE_v1.0_FREEZE.md` all cite campaign numbers produced by the same removed harness.
- **Impact:** a reader trusting the "readiness" chain inherits unverifiable simulation evidence.

---

## 3. What IS reproducible today (verified this audit)

1. `python simulation/test_simulator.py` → 127/127 (committed, seeded, deterministic).
2. Seed determinism: identical seed → identical metrics (verified with seed 42 × 2 runs).
3. Flood-baseline regression: seed 7/20-cycle flood run matches the hardcoded table in `test_simulator.py` byte-for-byte.
4. `firmware/build_native/test_native.exe` → 20/20.
5. `python -m platformio run -e esp32s3-devkitc-1` → SUCCESS.

---

## 4. Resolution (per audit Phase 10, P0 class — no fabricated numbers)

Per the rules of this audit, no replacement results were invented. The fixes performed:

1. **Restore reproducibility by committing a campaign harness** — `simulation/campaigns.py` re-implements the experiments declared in the two campaign reports (baseline, gateway failure, node failure, battery depletion, flat loss, ring topologies, drift, density, cascade, partition, traffic) using only the simulator's public API and the exact seeds/parameters stated in the reports.
2. **Re-run every experiment with the committed harness** and save raw outputs to `simulation/output/` (CSV + JSON) so numbers are auditable.
3. **Regenerate the two campaign reports' tables from the harness output**, replacing the "harness removed" admissions with the actual committed reproduction; where regenerated numbers differ from the original claims, the difference is stated explicitly (regenerated values are authoritative; original values are marked as removed-harness claims).
4. **Banner the validation report** as historical, correct its baseline (127 asserts), and point its scenario definitions at the harness.
5. No field/HIL claims were added anywhere; hardware evidence remains zero.

See `docs/CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md` (P0-1/P0-2/P0-3) and the regenerated reports for the result of steps 1–3.
