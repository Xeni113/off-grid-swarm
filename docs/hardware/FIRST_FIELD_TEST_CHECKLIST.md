# FIRST_FIELD_TEST_CHECKLIST — Deployment & Validation Day

**Rev B0 · 2026-08-15 · Companion: `docs/FIELD_TRIAL_EXECUTION_GUIDE.md` (metrics + methodology), `docs/ASSET_PROTECTION_TEST_PLAN.md` (failure injection), `docs/hardware/ANCHOR_AND_TETHER_DESIGN.md` (mooring), `docs/hardware/BUOYANCY_SURVIVAL_ANALYSIS.md` (flotation).**
Precondition: `FIRST_POWER_ON_CHECKLIST.md` fully green. This is the **validation day**, not the endurance trial — prove the node works in the field for a few hours, then retrieve.

---

## Phase 0 — Pre-deployment (shore, 30 min)

- [ ] Bench checklist §1–5 re-verified this morning (firmware same build hash)
- [ ] Battery at 100 % (DMM ≥ 3.35 V); spare charged pack in the boat
- [ ] Enclosure sealed: gaskets clean, glands torqued, vent unobstructed, desiccant fresh
- [ ] USB-C port plugged; dielectric grease on connector interfaces
- [ ] Antenna whip tightened + weather boot seated; mast/bracket fasteners 316 SS only
- [ ] Probe cable: no chafe points, lashed with strain relief, transducer clean
- [ ] Mooring kit: anchor, 2 m chain leader + zinc anode, swivel, PP rope, scope plan (≥ 2.5× depth)
- [ ] Site recon data: staff gauge reading (manual reference), depth, current estimate, GPS waypoint (phone) — **V1 has no onboard GPS; position is site-surveyed**
- [ ] Field kit: multimeter, spare glands, spare fuse/PTC, dielectric grease, zip ties, second battery, test log, phone for staff-gauge photo

## Phase 1 — Deployment (30–45 min)

- [ ] Probe datum measured at deployment: probe depth below surface (tape) + staff gauge reading → record
- [ ] Transducer freeboard measured → record (feeds stage math, `SENSOR_CALIBRATION_GUIDE.md` §6)
- [ ] Anchor set; rope scope set; buoy positioned downstream of probe line (no chafe)
- [ ] Node powered; confirm: boot banner, `STATUS`, radio OK, no faults
- [ ] **First TX confirmed at the gateway** (serial/phone link) with RSSI
- [ ] Node stage vs staff gauge: manual reading ± 20 mm
- [ ] Panel in sun: `solar` mV > 0, `charge=1`
- [ ] Battery V: drops ≤ 0.05 V in the first 30 min (no mystery load)

## Phase 2 — Live validation (2–4 h on site)

- [ ] **Delivery:** every telemetry packet received at gateway; delivery ratio target > 90 % over the session
- [ ] **Stability:** no resets; wake cadence = 5 min HEALTHY; VEXT off in sleep (spot-check)
- [ ] **Stage track:** water level track correlates with observed river level (rain/fill visible in data)
- [ ] **Tamper drill:** open the lid 10 s → tamper alert appears at gateway within alarm cadence (30 s)
- [ ] **Geofence drill (V1.1):** carry node > allowed radius → breach alert at gateway
- [ ] **Recovery beacon (V1.1):** gateway `BEACON ON` → LED/buzzer strobes; `BEACON OFF` stops
- [ ] **Failure injection (subset):** pull probe connector → fault bit 0x01 in next payload (node survives); reinsert
- [ ] **TX-failure:** momentarily shield antenna → retry logged, node alive

## Phase 3 — Retrieval & teardown (30 min)

- [ ] Node recovered; enclosure opened over a dry cloth — **bone dry inside** (any moisture = seal audit)
- [ ] Battery V recorded (compare to start: endurance data point)
- [ ] Glands/vent inspected; desiccant color check
- [ ] Probe transducer + cable inspected for debris/chafe
- [ ] Zinc anode + chain inspected; mooring wear noted
- [ ] Data dump: all logs to the lab machine; staff-gauge photos timestamped
- [ ] Test log completed in `field-tests/test_log_template.md` (delivery %, resets, RSSI/SNR, battery delta, water-level track, drill results)

---

## Acceptance criteria (pass = deployment validated)

| Criterion | Target |
|---|---|
| Delivery ratio (session) | > 90 % |
| Node resets | 0 |
| Stage vs staff gauge | ± 20 mm |
| Battery delta (4 h) | ≤ 0.1 V |
| Enclosure after retrieval | bone dry |
| Tamper / beacon / geofence drills | all pass |
| Fault injection | visible fault flag, node survives |

**If any acceptance criterion fails:** do not re-deploy the same node until the root cause is logged and fixed. Record the failure — the field-trial methodology (`FIELD_TRIAL_EXECUTION_GUIDE.md`) treats failures as data, not just problems.
