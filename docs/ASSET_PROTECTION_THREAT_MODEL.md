# Asset Protection Threat Model — Off-Grid Swarm Buoy-Bots

**Date:** 2026-08-15
**Scope:** Every way a field node can be lost or degraded — theft, drift, anchor failure, flooding, tampering, retrieval failure — ranked by risk × impact, with the software/hardware countermeasure for each.
**Context:** Humanitarian infrastructure, not a military system. Priorities: reliability, low power, low BOM cost, field practicality. The complete mitigation software lives in `firmware/src/asset_protection/` and is documented in the module READMEs and `docs/ASSET_PROTECTION_TEST_PLAN.md`.

---

## 1. Risk matrix

Severity: **5** = total node loss / public harm · **4** = node lost but data recoverable · **3** = data loss · **2** = degraded operation · **1** = nuisance.
Likelihood: 5 = certain this season · 4 = likely · 3 = possible · 2 = unlikely · 1 = rare.
**Risk = Likelihood × Severity** (max 25). Ranked by risk.

| Rank | Threat | Likelihood | Severity | Risk | Loss mechanism | Countermeasure | Status |
|---|---|---|---|---|---|---|---|
| 1 | **River drift / anchor drag** | 5 | 4 | 20 | Mooring line parts or anchor drags; buoy floats downstream | Anchor redundancy (`ANCHOR_AND_TETHER_DESIGN.md`), IMU motion analysis, geofence breach alert | ✅ SW / 📐 HW |
| 2 | **Battery depletion** | 4 | 4 | 16 | Node sleeps forever before retrieval | Final telemetry + emergency save + hibernation (`battery_recovery_manager`) | ✅ SW |
| 3 | **Flood overtopping / debris collision** | 4 | 3 | 12 | Buoy submerged, antenna/cabin flooded, node killed | Positive buoyancy margin (`BUOYANCY_SURVIVAL_ANALYSIS.md`), alarm cadence, fault flags | ✅ SW / 📐 HW |
| 4 | **Theft (opportunistic)** | 3 | 4 | 12 | Node removed; recovery impossible without evidence | Tamper detection, movement analysis, geofence, recovery beacon, last-seen DB | ✅ SW / 🟡 HW |
| 5 | **Communication loss (node alive, unreachable)** | 4 | 3 | 12 | Debris/vegetation/antenna damage; node presumed lost | Neighbor/RSSI history, recovery beacon, retrieval plan | ✅ SW |
| 6 | **Enclosure tampering** | 3 | 3 | 9 | Lid opened; battery/board stolen; ingress | Enclosure-open detection + mesh alert | ✅ SW / 🟡 HW |
| 7 | **Anchor failure (premature)** | 3 | 4 | 12 → (tied, list below) | Single-point anchor fails | Backup tether + primary anchor sizing | 📐 HW |
| 8 | **Accidental removal** (fishermen, sand-mining crew) | 3 | 3 | 9 | Node moved, not malicious | Mount-removal + movement detection, geofence | ✅ SW |
| 9 | **GPS failure** | 2 | 3 | 6 | Position unknown during drift | Graceful UNKNOWN geofence, IMU/RSSI drift evidence, last-known fix persisted | ✅ SW |
| 10 | **Vandalism** | 2 | 3 | 6 | Deliberate damage | Tamper latch, low-cost replacement design | ✅ SW |
| 11 | **Retrieval failure** (can't find node at season end) | 3 | 3 | 9 | No position/beacon aids | GPS snapshots, recovery beacon, beacon-on-command | ✅ SW / 🟡 HW |
| 12 | **Silt burial / cable chafe** (buoy probe) | 3 | 2 | 6 | Sensor lost, node fine | Probe PTC + Vext switching (V1 doc), fault flags | ✅ SW |

**Top three:** (1) drift/anchor drag, (2) battery depletion, (3) flood overtopping + theft. All three have a software mitigation implemented this pass; the two hardware mitigations (anchor redundancy, buoyancy margin) are specified in companion documents.

---

## 2. Threat-by-threat analysis

### 2.1 River drift / anchor drag (risk 20)
- **Physics:** Assam flood currents reach 1–3 m/s on the Brahmaputra; a 6,400 mAh buoy with a 2 W panel is a sail. Mooring drag is the dominant failure.
- **Detection:** IMU transport signature (sustained motion + orientation change) → `TAMPER_MOVED`/`TAMPER_PROLONGED`; geofence breach when position fixes exist; neighbor/RSSI loss.
- **Recovery:** beacon on command, last-seen DB with final position, anchor redundancy gives the buoy a second chance to stay put.
- **Residual risk:** a parted tether at 3 m/s is unrecoverable without GPS; GPS remains a V1.1 decision (`ENGINEERING_MATURITY_REPORT.md` §3.8).

### 2.2 Battery depletion (risk 16)
- **Detection:** energy classification (`HEALTHY/CONSERVE/CRITICAL/BROWNOUT_GUARD`) with hysteresis.
- **Mitigation:** one final fault-flagged telemetry packet at CRITICAL entry, emergency save state persisted (position, faults, tamper summary), 1 h hibernation cadence, solar recovery re-arms normal duty.
- **Residual risk:** a dead cell at <2.5 V cannot be woken by solar on a damaged charger; physical retrieval is the only option (hence the beacon + DB).

### 2.3 Flood overtopping / debris (risk 12)
- **Detection:** tilt alarm >30° (capsize), water stage alarm, motion signature.
- **Mitigation:** positive buoyancy with flooding margin (`BUOYANCY_SURVIVAL_ANALYSIS.md`), alarm cadence 30 s so the last known state is transmitted early, fault flags distinguish "sensor under water" from "sensor dead".
- **Residual risk:** sustained debris impact can shear the antenna/cabin; BOM-level robustness is the countermeasure, not software.

### 2.4 Theft (risk 12)
- **Detection layers:** enclosure-open (switch, when fitted) → mount-removal (tilt heuristic or contact) → transport signature (IMU) → prolonged displacement → geofence breach (when GPS fitted).
- **Alerts:** all tamper flags travel in the telemetry `fault`/`tamper` fields at alarm cadence; the latches persist across power cycles and can only be cleared by an authorized `REARM`.
- **Recovery:** `RECOVER` mesh command or `RECOVER=1` serial command activates the LED/buzzer beacon for 15 min (energy-gated).

### 2.5 Communication loss (risk 12)
- **Detection:** gateway sees missing telemetry; node itself can't detect its own silence.
- **Mitigation:** neighbor/RSSI history in the recovery DB (who heard me last, at what signal), recovery beacon for search crews, alarm retransmission journal.
- **Residual risk:** a node behind a levee with a broken antenna is undetectable by RF; the field plan must include periodic physical spot-checks.

### 2.6 Enclosure tampering (risk 9)
- **Detection:** reed/microswitch on the lid (debounced 2 s), latched `TAMPER_ENCLOSURE_OPEN`; without a fitted switch the system stays quiet (no false alarms from a floating pin).
- **Mitigation:** alarm telemetry, beacon on command, tamper-evident sealing in the enclosure spec.

### 2.7 Anchor failure (risk 12)
- Covered by `ANCHOR_AND_TETHER_DESIGN.md`: primary anchor (drag plate) + backup tether (secondary chain) so a single failure degrades to drift-with-last-position instead of free drift.

### 2.8 Accidental removal (risk 9)
- Same detection stack as theft but with lower suspicion threshold: mount-removal heuristic + geofence. Alert wording in ops is "node displaced — verify", not "stolen".

### 2.9 GPS failure (risk 6)
- The system is designed to operate GPS-less: geofence reports UNKNOWN (never a false breach), drift detection runs on IMU + RSSI, and the last known fix is persisted so a GPS that dies mid-season still leaves a recovery datum.

### 2.10 Vandalism (risk 6)
- Tamper latches, low-cost replacement design, and the fact that a destroyed node still reports `FAULT_TAMPER` before dying.

### 2.11 Retrieval failure (risk 9)
- Recovery DB (last-seen neighbors, RSSI, GPS snapshots) + recovery beacon + the field retrieval procedure in `ASSET_PROTECTION_TEST_PLAN.md` §7.

### 2.12 Silt burial / cable chafe (risk 6)
- Probe on a PTC-protected switched rail (V1 hardware), fault-flagged telemetry when the probe goes dead — a buried probe reads "sensor error", never "dry riverbed".

---

## 3. Design principles (humanitarian framing)

1. **Lowest common denominator hardware:** every software feature degrades gracefully — no switch fitted, no GPS, no buzzer → the node still detects movement and reports.
2. **False-alarm discipline:** absence of evidence is not evidence (geofence UNKNOWN, enclosure switch must be explicitly fitted); a flood-warning network that cries wolf is ignored.
3. **Persist, don't panic:** all critical state (alarm latch, tamper latch, geofence breach, emergency save, last-seen) survives reboot and battery cycling.
4. **Power first:** every feature is energy-gated; a beacon can only run while the battery allows, and always auto-deactivates.
5. **Operator-controlled:** nothing auto-triggers a beacon; activation is remote (`RECOVER` command) or local serial only.

---

## 4. Hardware add-on note (honest)

The following are **proposed V1.1 pins, not in the current BOM** (see `hardware/archive/README_V0.md` and the V1 hardware package):

| Add-on | Pins (proposed) | Est. BOM | Needed for |
|---|---|---|---|
| Enclosure reed switch + magnet | GPIO 16 | ~$0.50 | Tamper-open detection |
| Recovery LED | GPIO 18 | ~$0.10 | Visual beacon |
| Recovery buzzer (N-MOS) | GPIO 21 | ~$0.40 | Audible beacon |
| GPS module (u-blox / ATGM336H) | UART1 GPIO 47/48 | ~$6–10 | Geofence + drift ground truth |

Software for all four is implemented and compiles with the pins defined; the node runs correctly with none of them fitted.
