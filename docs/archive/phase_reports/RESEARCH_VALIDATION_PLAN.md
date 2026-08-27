# Research Validation Plan — Off-Grid Swarm Mesh "Buoy-Bots"

**Date:** 2026-08-15
**Target venue tier:** IEEE Sensors / IEEE IoT Journal; KAIST/IIT workshop-track publication.
**Principle:** every claim must be falsifiable with a pre-registered metric and an executable measurement path. No result is claimed before the dataset exists.

---

## 1. Research questions and hypotheses

| ID | Hypothesis (falsifiable) | Null |
|---|---|---|
| H1 | A deduplicated flood mesh delivers ≥ 90% of telemetry to the gateway over 5 hops at 5-min cadence under 2%–20% link loss | delivery < 90% |
| H2 | FADCR (ETX + degradation prediction) reduces gateway delivery cost vs. blind flooding by ≥ 25% in lossy, dynamic topologies | no significant difference |
| H3 | A 6,400 mAh LiFePO4 + 2 W solar node sustains ≥ 6 months of 5-min reporting in Assam monsoon conditions (≥ 200 days zero-solar reserve) | reserve < 200 days |
| H4 | Buoy drift under flood current can be predicted to ±10 m from stage + current model, enabling anchorless positioning | prediction error > 10 m |
| H5 | Alarm latency (threshold breach → gateway) ≤ 30 s over ≥ 3 hops in a staged flood | latency > 30 s |

H1–H3 are testable **now** in the digital twin and confirmed in the field; H4–H5 require the field program (`FIELD_TRIAL_EXECUTION_GUIDE.md`).

---

## 2. Baselines (synthetic, pre-registered in the twin)

| Baseline | Definition | Source |
|---|---|---|
| Blind flooding | current V0 flood + dedup, no routing layer | `simulation/mesh_simulator.py` |
| FADCR routing | ETX-scored routes + failover + flood fallback | `simulation/fadcr.py` |
| Static-link ETX | no degradation prediction (cost from mean ETX only) | ablation of `fadcr.py` |
| LoRaWAN star | single-hop comparison numbers (from `research/protocol_evaluation.md`, re-derived) | document |

Run protocol: 30 seeded trials per (scenario, topology, loss) cell; report mean ± 95% CI. Seeds and parameter grid are fixed in `simulation/test_simulator.py` and documented in `simulation/README.md`.

---

## 3. Datasets

| Dataset | Contents | Status |
|---|---|---|
| D0 Twin corpus | delivery ratios, costs, collisions, energy for all scenario × seed cells | ✅ generated on demand (deterministic) |
| D1 T1 range | RSSI/SNR/PDR vs distance, vegetation class, weather | ⏳ pending trial T1 |
| D2 T2 endurance | hourly battery %/solar/charge/fault over 14 d | ⏳ pending trial T2 |
| D3 T3 flood | stage, alarm latency, persistence, fault classification | ⏳ pending trial T3 |
| D4 pilot | 1 season, 5 nodes, full telemetry | ⏳ pending pilot |

Every field dataset must carry: node ID, epoch timestamps, RSSI/SNR per hop, gateway receive time, battery/solar, weather notes, and a completed field log (template: `field-tests/test_log_template.md`). No dataset, no claim.

---

## 4. Evaluation metrics (definitions fixed)

| Metric | Definition |
|---|---|
| Packet delivery ratio (PDR) | unique frames received at gateway / frames originated, per node |
| Delivery cost | Σ per-hop transmissions per successful delivery (ETX-equivalent) |
| Alarm latency | breach time − first alarm frame at gateway |
| Energy reserve | days of operation at zero solar from measured mAh/day |
| Prediction error (H4) | RMS of modeled vs observed buoy position over a flood episode |
| Misclassification rate | fault frames labeled as valid data (and vice versa) |

---

## 5. Statistical methodology

- **Pre-registration:** hypotheses, metric definitions, seeds, and sample sizes fixed before data collection (this document is the registration; version it on any change).
- **Randomization/seeding:** twin runs use a fixed seed grid (30 seeds) — no cherry-picking; field trials randomize node placement within constraints.
- **Effect size:** report Cohen's d or Cliff's delta for H2 (FADCR vs flood), not just p-values.
- **Confidence:** 95% bootstrap CIs (1,000 resamples) for all delivery/energy metrics.
- **Multiple comparisons:** pairwise differences only where H2 pre-registers; familywise correction (Bonferroni) if more than one pairwise contrast is reported.
- **Outliers:** field-link drops and node deaths are *results*, not outliers — report them; never impute missing telemetry as delivery.
- **Reproducibility:** seeds, configs, and scripts committed; twin version pinned in the paper's artifact appendix.

---

## 6. Reproducibility checklist (for submission)

- [ ] Twin corpus: `python simulation/test_simulator.py` (127 asserts) + documented seed grid — commit output JSON.
- [ ] Firmware version: build hash + `STATUS` dump for every trial node.
- [ ] Trial logs: raw gateway logs + field templates committed under `field-tests/trials/`.
- [ ] Model/config: `simulation/fadcr.py` constants and `platformio.ini` pinned in the artifact.
- [ ] Analysis script: one script that turns raw logs into every metric table (to be added with the first dataset — D0 generator exists in the twin).
- [ ] License/permissions: site access and WPC band notes in the appendix.

---

## 7. Publication roadmap

| Milestone | Deliverable | Evidence needed |
|---|---|---|
| M1 (now) | Digital-twin validation of H1–H3 with FADCR | D0 corpus + twin test suite |
| M2 | Range characterization paper (short) | D1 |
| M3 | System + endurance paper | D2 + D3 |
| M4 | Full pilot analysis (season) | D4 |
| M5 | Anchorless buoy positioning (H4) | D4 + drift model |

M1 is achievable without hardware; M2–M5 are gated on the field program in `FIELD_TRIAL_EXECUTION_GUIDE.md`.

---

## 8. Ethics and safety

- Flood-warning claims must be calibrated: publication states detection latency and fault rates, never unqualified "flood detection".
- No human-subject data; deployment sites are public water infrastructure.
- Failure disclosure: every paper reports node deaths, misclassifications, and loss events — the dataset IS the audit trail.
