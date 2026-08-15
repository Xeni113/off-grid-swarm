# Asset Protection Test Plan — Off-Grid Swarm

**Date:** 2026-08-15
**Purpose:** Validate every asset-protection feature on real hardware before seasonal deployment. Each test has a procedure, a pass criterion, and the software/hardware it exercises. Companion: `docs/HARDWARE_INTEGRATION_GUIDE.md` (bench bring-up), `docs/FIELD_TRIAL_EXECUTION_GUIDE.md` (network trials).

**Precondition (T0 bench):** the node passes the bring-up checklist in `HARDWARE_INTEGRATION_GUIDE.md`, including the proposed add-on pins (enclosure switch GPIO16, LED GPIO18, buzzer GPIO21, GPS UART GPIO47/48) when fitted.

---

## 1. Test matrix

| # | Test | Type | Feature(s) | Pass criterion |
|---|---|---|---|---|
| T1 | Enclosure-open detection | Bench | tamper_manager | `fault` bit 0x10 + `tamper` bit 0x01 within 2 s + 1 mesh cycle |
| T2 | Mount-removal (tilt) | Bench | tamper_manager | Tilt past tolerance for 10 s → `tamper` bit 0x02 |
| T3 | Movement / transport detection | Bench+field | movement_analyzer | Vehicle ride (see §4) triggers `tamper` bit 0x04 within 60 s |
| T4 | Prolonged displacement | Field | movement_analyzer | Transport > 15 min → `tamper` bit 0x08 |
| T5 | Geofence breach | Field (GPS) | geofence_manager | Move node > radius → `zone` 1 + `fault` bit 0x20 within one check interval (60 s) |
| T6 | Geofence unknown/no-GPS | Bench | geofence_manager | No GPS → `zone` 2, never a false breach |
| T7 | Alarm cadence on tamper | Bench | telemetry | After T1/T3, telemetry cadence drops to 30 s until re-armed |
| T8 | Latch persistence | Bench | config NVS | Tamper latch survives power cycle; only `REARM` clears |
| T9 | Recovery beacon (LED) | Bench | recovery_manager | `RECOVER=1` → LED strobes 15 min; auto-off after |
| T10 | Recovery beacon (buzzer) | Bench | recovery_manager | Buzzer mode only at HEALTHY energy; rejected at CONSERVE |
| T11 | Remote RECOVER via mesh | Field (2 nodes) | recovery_manager | Second node's `RECOVER` command activates target's beacon |
| T12 | Final telemetry + emergency save | Bench | battery_recovery_manager | At 3.0 V: one fault-flagged final packet + NVS save; no repeated TX |
| T13 | Hibernation cadence | Bench | battery_recovery_manager | CRITICAL → 1 h wakes, no TX; recovery to >3.15 V restores normal duty |
| T14 | Last-seen DB | Field (2 nodes) | node_recovery_database | Neighbor list shows last RSSI/time; survives reboot (NVS) |
| T15 | Anchor failure simulation | Field | (mooring) | Part the primary rope → backup holds; buoy within 30 m after 1 h flood |
| T16 | Drift event | Field | geofence+analyzer | Release buoy downstream → movement + geofence alerts fire |
| T17 | Retrieval drill | Field | beacon + DB | Crew locates node from last-seen + beacon in < 30 min |
| T18 | Battery-critical shutdown | Bench | power + battery mgr | No reset loop at threshold crossings; recovery without intervention |

---

## 2. Bench tests (T1–T10, T12–T14)

Setup: node on bench supply; serial console; second node or serial gateway for mesh observation.

- **T1:** fit the reed switch; open the lid → expect `tamper=1` and 30 s cadence within 3 s.
- **T2:** tilt the node >25° for >10 s → `tamper=2`.
- **T3:** place the node on a vibrating table / car seat; drive 30 s → `tamper=4`. Calibrate `transportRatio` from the logged motion samples (the analyzer README documents the tunables).
- **T5 (GPS fitted):** `POS=<deployment>`, `RAD=200`; carry the node 300 m away → `zone=1` at next check. Without GPS: T6 (`zone=2` always).
- **T8:** power-cycle with a latched tamper → flags restored; `REARM` clears and returns cadence to 5 min.
- **T9/T10:** `RECOVER=1` → LED strobe 15 min, auto-off; at `CONSERVE` energy (bench supply set to 3.1 V) buzzer activation is rejected with a log line.
- **T12:** drop bench supply to 3.0 V → exactly one final packet with `fault` bit 0x08, then emergency save; verify the NVS record via `STATUS` (extended) or a re-boot log line.
- **T14:** with two nodes exchanging, `STATUS`-dump neighbor records; reboot → records survive.

## 3. Mesh command test (T11)

Node A (target) + Node B (controller) + gateway. From B's serial: broadcast `{"cmd":"RECOVER","node":"<A-id>","nonce":1}` via a serial debug command. Pass: A's LED strobes; A's log shows the command. Wrong target ID → no effect (addressing works).

## 4. Field tests (T3 field variant, T4, T15–T17)

- **Vehicle ride:** tape the node in a car; 5 min city drive → `tamper=4`; 20 min highway → `tamper=8`. Record IMU samples for threshold calibration.
- **Anchor failure (T15):** deploy per `ANCHOR_AND_TETHER_DESIGN.md`; part the primary rope with a knife at the buoy eye; observe the buoy stays within 30 m for 1 h (chain + grapple), then verify motion alerts fired when it swung free.
- **Drift (T16):** release the buoy upstream; log movement/geofence alerts; recover downstream. **Only in calm conditions with a recovery boat on standby.**
- **Retrieval drill (T17):** hide/release a beaconing node; crew uses the last-seen DB (final coordinate) + beacon (LED by day, buzzer by night) — time to find ≤ 30 min.
- **Battery-critical (T18):** with a drained cell, verify no reset loop, hourly wake, and that solar input restores normal operation within one hour of recovery above 3.15 V.

## 5. Data captured

Per test: node ID, timestamps, tamper/zone/fault values at 1 s resolution (gateway log), battery voltage, and the completed `field-tests/test_log_template.md`. All results feed `RESEARCH_VALIDATION_PLAN.md` (H4/H5 baselines) and the threshold tuning table in the movement-analyzer README.

## 6. Safety

- Drift and anchor tests require a recovery boat and a downstream observer; never unattended.
- Buzzer tests at HEALTHY only; loud but short (15 min max).
- All field tests obey the 865–867 MHz band and site-permission rules (`FIELD_TRIAL_EXECUTION_GUIDE.md` §7).
