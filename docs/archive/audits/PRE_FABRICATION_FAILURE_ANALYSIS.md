# PRE_FABRICATION_FAILURE_ANALYSIS — Phase 8

**Date:** 2026-08-17 · **Author:** Independent Certification Board
**Method:** actively attempt to break the design. Each finding states the
failure, the mechanism, whether it is mitigated, and the residual risk at the
fabrication decision point. Severity: **CRITICAL** (blocks) / **HIGH**
(must fix or explicitly accept before fielding) / **MEDIUM** (documented
limitation).

---

## 1. CRITICAL findings

### FA-1 — Security nonce reuse at uint16 seq wrap (unmitigated)
The AEAD nonce is `netId ∥ FNV-1a-32(origin) ∥ seq` where `seq` is `uint16_t`
(`mesh_security.cpp:51-55`). The NVS checkpoint (reserve-64-on-boot) prevents
*reboot* reuse but not **wrap** reuse: after 65,536 total TXs under one key
the sequence wraps, (a) reusing nonces → ChaCha20-Poly1305 keystream reuse
(confidentiality collapses; tags become forgeable with two plaintexts), and
(b) every subsequent frame has `seq < lastSeen` → replay-rejected by relays →
the mesh silently stops delivering that node's data. **Reachability:** ≈227
days at the 5-min cadence; ≈23 days in continuous 30 s alarm; a single
alarm-latched month wraps the counter. The security report's guarantee ("TX
uniqueness of `seq` is guaranteed") is false at this boundary. **No test
exercises it.** → **BLOCKER (CC-1).**

### FA-2 — No watchdog: unattended node can brick silently
Zero watchdog calls in `firmware/src` (grep-verified). A hung radio driver,
I2C hang, or lockup leaves the node draining the battery with no recovery —
the failure the deep-sleep retry in `main.cpp` only covers for *init*
failures. Unattended buoy deployment (the whole point) without a task/watchdog
is a known-open G7 item. → **BLOCKER for unattended field use; not needed for
bench bring-up.**

### FA-3 — No PCB design exists; the carrier board cannot be fabricated
Zero schematic/layout/Gerber/DRL/POS files in the tree (glob-verified). The
`hardware/pcb/` package is **design inputs** (netlist XML, stackup, placement,
fab notes, acceptance gates) — complete and internally consistent, but a fab
house has nothing to run. `BOM_FINAL.md` row 2 (carrier PCB $3.00) is not
orderable. → **BLOCKER (P1-2).**

## 2. HIGH findings

### FA-4 — Zero hardware-in-the-loop evidence (PB-1 / P1-3)
Every electrical value in the repo is estimated: sleep ≤ 30 µA, TX/RX current,
solar harvest, sensitivity, divider accuracy. The power model (32 mAh/day,
200-day endurance) is **arithmetic, not measurement**. Nothing can be
fabricated with confidence in the endurance claims until the bench node
produces [MEASURED] rows. → **BLOCKER for any endurance/field claim; the bench
build is the unblocking step.**

### FA-5 — ALOHA without CAD at fleet scale
TX backoff is random delay; no listen-before-talk. Documented collision
behavior is fine for a 3-node demo, will not hold for the 100-node pilot
(`DEPLOYMENT_ROADMAP` G11, `MESH_READINESS_REPORT`). Not a prototype-fabrication
blocker (prototype ≠ fleet) — a documented scaling limit.

### FA-6 — Adaptive BOOST ×8 airtime with no duty-cycle enforcement
The adaptive engine BOOSTs weak links to SF12 (≈8× airtime) and the sim shows
airtime *increases* on lossy topologies. The firmware has no 1% duty-budget
refusal rule (airtime is only *accounted* in the twin). An SF12-boosted node
on a weak link can exceed regional duty limits in field use. SF application
is gated OFF by default (`adaptiveSf=false`), which caps the exposure until a
coordination policy exists — but TX-power-only adaptation does not eliminate
it. → **Mitigated-by-default; must be revisited when SF adaptation is enabled.**

### FA-7 — Gateway is a serial printer, not a network bridge (TC-2)
No WiFi/MQTT/HTTP/SD egress exists. A deployed sink cannot deliver data
off-site. Documented as P2/out-of-V1-scope; it limits what a field prototype
can prove (range, not remote visibility).

### FA-8 — Stale certification numbers (CC-2)
`BLOCKER_STATUS_MATRIX.md` / `REPOSITORY_CERTIFICATION.md` /
`MANUFACTURING_READINESS.md` / `FADCR_FIRMWARE_REPORT.md` cite 27/27, 34/34,
127/127, RAM 7.5–9.4 % — the measured tree is 44/44, 146/146, RAM 9.6 %.
A builder following the "current truth" pointer chain gets stale numbers.
→ Safety-of-information issue; every doc with a `HISTORICAL SNAPSHOT` banner
that points at `BLOCKER_STATUS_MATRIX.md` points at stale data.

## 3. MEDIUM findings (documented limitations, not blockers)

- **FA-9 — Replay window is RAM-only.** Last-seen per origin resets on boot
  (documented in `MESH_SECURITY_REPORT.md`); an attacker replaying frames
  from before the reboot window succeeds until new traffic advances the
  window. Bounded risk (frames must still verify cryptographically).
- **FA-10 — millis() rollover ≈49.7 days.** Uptime timestamps wrap
  (`ENGINEERING_MATURITY_REPORT.md` §3.6); payload `timestamp` is uptime
  seconds — a 6-month deployment exceeds the range. Documented, unfixed.
- **FA-11 — I2C over 10 m probe cable.** 2.2 kΩ pull-ups at buoy end, 100 kHz,
  100 Ω series + TVS — plausible but [INFERRED]; bench test is the gate.
- **FA-12 — Single-SF RX constraint.** A node changing SF deafens itself to
  neighbors (adaptive SF gated OFF by default — correct default).
- **FA-13 — VEXT polarity.** Frozen circuit (DMG2305 + 2N7002 inverter,
  HIGH=ON) matches firmware; the archive V0 sketch (LOW=ON) is legacy.
  Bench DMM check is the gate (G5).
- **FA-14 — Alarm source is `waterLevelMm`, not the new `stageMm`** — the
  MS5837 stage is delivered in telemetry but the alarm threshold still uses
  the ultrasonic. Documented follow-on, not a defect.
- **FA-15 — Battery quantity drift (CC-3).** Procurement lists 4 cells; the
  BOM builds 8 (2 parallel per node × 4 nodes). Ordering as listed under-builds
  by 4 cells.
- **FA-16 — Transient parity flake observed.** One `link_adaptation_parity`
  firmware-replay run failed under back-to-back chained invocations; the
  standalone re-run and the full chained re-run both PASSED. Attributed to a
  build-artifact timing issue in the MSVC runner, not a parity defect —
  recorded for the runner's reproducibility, not hidden.
- **FA-17 — `[CLASS]` commodity items.** Antenna, cells, enclosure, glands,
  JSN-SR04T, GY-521, PCM, fuse, resistor kit have no specific MPN (honestly
  labeled). The builder must choose a brand at order time — a real
  procurement step, not a blocker for the bench path.

## 4. Failure-analysis verdict

**Two CRITICAL, code-level defects (FA-1 nonce wrap; FA-3 no PCB) and one
CRITICAL runtime gap (FA-2 watchdog) are unresolved.** FA-1 and FA-2 are in
the shipped firmware; FA-3 is the fabrication gate itself. FA-4 means no
electrical claim is measured. The board therefore cannot certify prototype
fabrication readiness. Bench bring-up remains safe to START (it is the
mechanism that produces FA-4's measurements and validates the rest).
