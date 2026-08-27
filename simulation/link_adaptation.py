"""Adaptive LoRa link optimization - decision engine + airtime model.

SOURCE OF TRUTH for the firmware port (firmware/src/link_adaptation.h):
this module is the reference implementation of the adaptive SF / TX-power
decision engine. Parity is enforced by tests/link_adaptation_parity/: the
fixture generator runs THIS engine to compute the expected decisions for
deterministic metric sequences; the native test suite replays the identical
inputs against the C++ engine and must reproduce every decision.

Inputs are restricted to repository-supported metrics (docs + firmware):
  - RSSI (dBm)  - observed per frame (LoRaManager::pollReceive -> getRSSI)
  - SNR (dB)    - observed per frame (getSNR)
  - ETX         - FADCR link cost (fadcr.py / fadcr_router.h LinkQuality)
  - retries     - per-link retransmission/failure count (sim: link-failure
                  tally; firmware: 0 until an ACK layer exists - documented
                  knowledge horizon, same as FADCR's successes-only ETX)
  - samples     - number of observed outcomes (FADCR history length)

No new physical measurements are invented. RSSI/SNR/ETX/retries/samples all
exist in the repository today. The mode thresholds below are DESIGN
PARAMETERS of this mission (no repo policy existed); their provenance is
documented in docs/LINK_ADAPTATION_REPORT.md.

Modes (each a fixed (SF, TX power) operating point):
  SAVE  (SF7,  +14 dBm)  strong link: minimise airtime + PA energy
  MID   (SF9,  +20 dBm)  nominal (firmware config defaults)
  BOOST (SF12, +22 dBm)  weak link: maximise robustness (protocol max)
The SF set {7,9,12} and power set {+14,+20,+22} dBm come from the
repository's field-test template (field-tests/test_log_template.md).
ETX_DEGRADED (3.0) is the FADCR constant (fadcr.py); ETX_SAVE_MAX,
RSSI/SNR thresholds, MIN_HOLD_MS and MIN_CONSECUTIVE are anti-oscillation
design parameters (hysteresis band + persistence requirement).

Real-radio constraint (firmware integration only): the SX1262 receiver is
configured for a single spreading factor, so applying a non-nominal SF
changes BOTH the node's TX and RX SF. In an uncoordinated single-SF mesh
that would make neighbors unable to hear each other. The firmware therefore
gates SF application behind the `adaptiveSf` config flag (default OFF) while
TX-power application (receiver-agnostic) is ON by default; the ENGINE always
selects both. See docs/LINK_ADAPTATION_REPORT.md section 3.
"""

from dataclasses import dataclass
from enum import IntEnum
from math import ceil

# ---------------------------------------------------------------------------
# Modes and operating points
# ---------------------------------------------------------------------------

class Mode(IntEnum):
    SAVE = 0
    MID = 1
    BOOST = 2


SF_SAVE, SF_MID, SF_BOOST = 7, 9, 12
PWR_SAVE, PWR_MID, PWR_BOOST = 14, 20, 22  # dBm

# Metric thresholds (design parameters; see module docstring)
RSSI_STRONG = -100.0   # dBm  - at/above this the link is treated as strong
RSSI_WEAK = -125.0     # dBm  - below this the link is treated as weak
SNR_STRONG = 6.0       # dB   - at/above this the link is treated as strong
ETX_SAVE_MAX = 1.5     # ETX at/below which a well-observed link is strong
ETX_DEGRADED = 3.0     # FADCR constant (fadcr.py) - degraded-link bound
MIN_HOLD_MS = 600000   # 10 min - no two changes closer than this
MIN_CONSECUTIVE = 3    # the target mode must persist N evaluations to apply
MIN_SAMPLES_SAVE = 4   # observation confidence for the ETX-based SAVE rule

# Neighbor RSSI/SNR history smoothing (design parameter; FADCR uses 0.2 for
# its p_success EWMA - a slightly higher alpha tracks RSSI faster)
EWMA_ALPHA = 0.3


def sf_of(mode: Mode) -> int:
    return (SF_SAVE, SF_MID, SF_BOOST)[int(mode)]


def power_of(mode: Mode) -> int:
    return (PWR_SAVE, PWR_MID, PWR_BOOST)[int(mode)]


def mode_of(sf: int, power: int) -> Mode:
    """Map an operating point to its mode. Only the three canonical points
    are recognized; anything else (e.g. a provisioned SF10) is treated as
    MID - the engine starts there and adjusts per the observed metrics."""
    if sf == SF_SAVE and power == PWR_SAVE:
        return Mode.SAVE
    if sf == SF_BOOST and power == PWR_BOOST:
        return Mode.BOOST
    return Mode.MID


# ---------------------------------------------------------------------------
# Engine
# ---------------------------------------------------------------------------

@dataclass
class LinkMetrics:
    """Link state fed to the engine for one evaluation."""
    rssi_db: float = -120.0   # -120 = unknown (FADCR unknown-link default)
    snr_db: float = 0.0       # 0 = unknown
    etx: float = 1.0          # FADCR ETX (optimistic 1.0 for unknown links)
    retries: int = 0          # per-link retransmission/failure count
    samples: int = 0          # observed outcomes for this link


class LinkAdaptationEngine:
    """Stateful adaptive SF/TX-power selector with hysteresis and
    anti-oscillation. Deterministic: evaluate() is a pure function of
    (metrics, now_ms) and the engine's own state."""

    def __init__(self, sf: int = SF_MID, power: int = PWR_MID):
        self._sf = sf
        self._power = power
        self._mode = mode_of(sf, power)
        self._last_change_ms = 0
        self._changes = 0          # 0 = never changed (first change exempt from hold)
        self._pending = 0          # consecutive evaluations of a differing target
        self._pending_mode = None

    # -- accessors ----------------------------------------------------------
    @property
    def sf(self) -> int:
        return self._sf

    @property
    def power(self) -> int:
        return self._power

    @property
    def mode(self) -> Mode:
        return self._mode

    @property
    def changes(self) -> int:
        return self._changes

    @property
    def last_change_ms(self) -> int:
        return self._last_change_ms

    # -- decision -----------------------------------------------------------
    def evaluate(self, m: LinkMetrics, now_ms: int) -> bool:
        """One evaluation. Returns True when the operating point changed.

        Target selection (hysteresis band):
          BOOST: rssi < RSSI_WEAK  OR  etx >= ETX_DEGRADED  OR  retries > 0
          SAVE:  rssi >= RSSI_STRONG  OR  snr >= SNR_STRONG  OR
                 (samples >= MIN_SAMPLES_SAVE AND etx <= ETX_SAVE_MAX)
          else MID.

        Anti-oscillation:
          - the target must differ from the current mode for MIN_CONSECUTIVE
            consecutive evaluations, AND
          - MIN_HOLD_MS must have elapsed since the last applied change
            (the very first change is exempt: a cold boot has no history).
        A reversion to the current mode resets the pending counter.
        """
        if m.rssi_db < RSSI_WEAK or m.etx >= ETX_DEGRADED or m.retries > 0:
            target = Mode.BOOST
        elif (m.rssi_db >= RSSI_STRONG or m.snr_db >= SNR_STRONG
              or (m.samples >= MIN_SAMPLES_SAVE and m.etx <= ETX_SAVE_MAX)):
            target = Mode.SAVE
        else:
            target = Mode.MID

        if target == self._mode:
            self._pending = 0
            self._pending_mode = None
            return False

        if self._changes > 0 and now_ms - self._last_change_ms < MIN_HOLD_MS:
            return False

        if target != self._pending_mode:
            self._pending_mode = target
            self._pending = 1
        else:
            self._pending += 1
        if self._pending < MIN_CONSECUTIVE:
            return False

        self._mode = target
        self._sf = sf_of(target)
        self._power = power_of(target)
        self._last_change_ms = now_ms
        self._changes += 1
        self._pending = 0
        self._pending_mode = None
        return True

    def reset(self, sf: int, power: int) -> None:
        self._sf = sf
        self._power = power
        self._mode = mode_of(sf, power)
        self._last_change_ms = 0
        self._changes = 0
        self._pending = 0
        self._pending_mode = None


# ---------------------------------------------------------------------------
# LoRa airtime (Semtech AN1200.13 / SX1261-62 datasheet formula)
# ---------------------------------------------------------------------------

def airtime_ms(payload_bytes: int, sf: int, bw_khz: float = 125.0,
               cr: int = 5, preamble: int = 12, crc: bool = True,
               ih: int = 0) -> float:
    """Packet airtime for a LoRa frame.

    Standard public formula (Semtech AN1200.13 "LoRa Modulation Basics",
    SX1261/62 datasheet, section on packet time on air); this closes the
    "SF/BW airtime" gap the twin audit flagged (ENGINEERING_MATURITY_REPORT
    section 3.6). cr is the coding-rate denominator minus 4 (5 = 4/5).
    ih = 0 (explicit header), crc on - the V1 protocol defaults. The result
    is a MODEL quantity for duty/energy accounting, not a measurement; the
    bench airtime measurement is the field validation.
    """
    if sf < 5 or sf > 12 or payload_bytes < 0:
        raise ValueError("invalid SF or payload length")
    de = 1 if sf in (11, 12) else 0  # low-data-rate optimization
    tsym_ms = (2 ** sf) / (bw_khz * 1000.0) * 1000.0
    n_pre = (preamble + 4.25) * tsym_ms
    num = 8 * payload_bytes - 4 * sf + 28 + (16 if crc else 0) - 20 * ih
    den = 4 * (sf - 2 * de)
    n_pay = 8 + max(ceil(num / den), 0) * (cr + 4)
    return n_pre + n_pay * tsym_ms


def demo() -> str:
    """Deterministic demo: a strong link relaxes to SAVE, a weak link
    boosts, and an alternating link never changes (anti-oscillation)."""
    lines = []
    eng = LinkAdaptationEngine()
    lines.append(f"start: SF{eng.sf} @ {eng.power} dBm ({eng.mode.name})")

    def step(rssi, snr, etx, retries, samples, now, label):
        m = LinkMetrics(rssi_db=rssi, snr_db=snr, etx=etx,
                        retries=retries, samples=samples)
        changed = eng.evaluate(m, now)
        lines.append(f"{label:22s} -> SF{eng.sf} @ {eng.power} dBm "
                     f"({eng.mode.name}) changed={changed}")

    step(-90.0, 9.0, 1.0, 0, 2, 600000, "strong (rssi/snr)")
    step(-90.0, 9.0, 1.0, 0, 3, 900000, "strong again")
    step(-90.0, 9.0, 1.0, 0, 4, 1200000, "strong 3x -> SAVE")
    step(-130.0, -4.0, 2.0, 0, 5, 1500000, "weak (rssi) - hold blocks")
    step(-130.0, -4.0, 2.0, 0, 6, 1800000, "weak (pending 1)")
    step(-130.0, -4.0, 2.0, 0, 7, 2100000, "weak (pending 2)")
    step(-130.0, -4.0, 2.0, 0, 8, 2400000, "weak 3x -> BOOST")
    step(-90.0, 9.0, 1.0, 0, 9, 2700000, "strong again (hold)")
    step(-90.0, 9.0, 1.0, 0, 10, 3000000, "strong again (pending)")
    step(-130.0, -4.0, 2.0, 0, 11, 3300000, "weak flip-flop")
    step(-90.0, 9.0, 1.0, 0, 12, 3600000, "strong flip-flop (no change)")
    return "\n".join(lines)


if __name__ == "__main__":
    print(demo())
