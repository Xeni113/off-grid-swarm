#!/usr/bin/env python3
"""Generate link-adaptation parity fixtures from the simulator (source of truth).

Parity proof: simulator adaptive engine == firmware engine.

The simulator (simulation/link_adaptation.py) is the repository's adaptive
SF / TX-power decision engine. This script runs deterministic metric
sequences through the simulator's LinkAdaptationEngine and emits:
  fixtures/link_adaptation_fixtures.hpp - C++ header: op sequences + the
    sim-computed expected decisions (compiled into the native test suite,
    which replays them against the firmware engine in
    firmware/src/link_adaptation.h and must reproduce every decision)
  fixtures/link_adaptation_fixtures.json - human-readable copy

Regenerate whenever the simulator adaptation behavior legitimately changes,
then re-run the native suite (the firmware must still match) and
tests/link_adaptation_parity/run_parity.py (which diffs this output against
the committed fixture).

Usage:  python tests/link_adaptation_parity/generate_fixtures.py
"""
import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "simulation"))
from link_adaptation import (LinkAdaptationEngine, LinkMetrics, Mode,  # noqa: E402
                             MIN_HOLD_MS, mode_of)

FIXTURES_DIR = os.path.join(os.path.dirname(__file__), "fixtures")

# Op types — MUST stay in sync with the enum in link_adaptation_fixtures.hpp
# and the replay in firmware/test/test_native.cpp.
OP_EVAL, OP_RESET = range(2)

SCENARIOS = {}


def scenario(name):
    """Decorator: register a scenario builder (list of op dicts)."""
    def wrap(fn):
        SCENARIOS[name] = fn
        return fn
    return wrap


def emit_eval(out, engine, m, now_ms):
    """Run one evaluation through the simulator engine and record the
    expected outcome (changed flag + resulting operating point)."""
    changed = engine.evaluate(m, now_ms)
    out.append(dict(
        type=OP_EVAL,
        rssi=round(m.rssi_db, 6), snr=round(m.snr_db, 6), etx=round(m.etx, 6),
        retries=m.retries, samples=m.samples, nowMs=int(now_ms),
        changed=1 if changed else 0,
        sf=int(engine.sf), power=int(engine.power), mode=int(engine.mode)))


@scenario("cold_start_unknown_stays_mid")
def s_cold_start():
    e = LinkAdaptationEngine()
    out = []
    for t in (0, 1, 2):
        emit_eval(out, e, LinkMetrics(), t)
    return out


@scenario("save_via_strong_rssi_after_consecutive")
def s_save_rssi():
    e = LinkAdaptationEngine()
    out = []
    for t in (0, 1, 2):
        emit_eval(out, e, LinkMetrics(rssi_db=-90.0), t)
    return out


@scenario("save_via_strong_snr")
def s_save_snr():
    e = LinkAdaptationEngine()
    out = []
    for t in (0, 1, 2):
        emit_eval(out, e, LinkMetrics(rssi_db=-110.0, snr_db=9.0), t)
    return out


@scenario("save_via_etx_samples")
def s_save_etx():
    e = LinkAdaptationEngine()
    out = []
    for s, t in ((1, 0), (2, 1), (3, 2), (4, 3), (4, 4), (4, 5)):
        emit_eval(out, e, LinkMetrics(etx=1.1, samples=s), t)
    return out


@scenario("boost_via_weak_rssi")
def s_boost_rssi():
    e = LinkAdaptationEngine()
    out = []
    for t in (0, 1, 2):
        emit_eval(out, e, LinkMetrics(rssi_db=-130.0), t)
    return out


@scenario("boost_via_degraded_etx")
def s_boost_etx():
    e = LinkAdaptationEngine()
    out = []
    for t in (0, 1, 2):
        emit_eval(out, e, LinkMetrics(etx=3.5, samples=4), t)
    return out


@scenario("boost_via_retry_count")
def s_boost_retries():
    e = LinkAdaptationEngine()
    out = []
    for t in (0, 1, 2):
        emit_eval(out, e, LinkMetrics(retries=1), t)
    return out


@scenario("min_hold_blocks_early_reversion")
def s_min_hold():
    # SAVE applied at t=2; a weak signal before the hold expires cannot revert.
    e = LinkAdaptationEngine()
    out = []
    for t in (0, 1, 2):
        emit_eval(out, e, LinkMetrics(rssi_db=-90.0), t)
    for t in (3, 4, MIN_HOLD_MS + 2, MIN_HOLD_MS + 3, MIN_HOLD_MS + 4):
        emit_eval(out, e, LinkMetrics(rssi_db=-130.0), t)
    return out


@scenario("flip_flop_never_changes")
def s_flip_flop():
    e = LinkAdaptationEngine()
    out = []
    seq = [-90.0, -130.0, -90.0, -130.0, -90.0, -130.0]
    for i, r in enumerate(seq):
        emit_eval(out, e, LinkMetrics(rssi_db=r), i * MIN_HOLD_MS)
    return out


@scenario("first_change_exempt_from_hold")
def s_first_change_exempt():
    # Two rapid legitimate changes: the first (t=2) is exempt from the hold;
    # the second (t=3,4,5) needs MIN_CONSECUTIVE but no hold distance from a
    # change that never happened... here the second change happens at t=5
    # (hold not elapsed since t=2 => blocked until hold passes).
    e = LinkAdaptationEngine()
    out = []
    for t in (0, 1, 2):
        emit_eval(out, e, LinkMetrics(rssi_db=-90.0), t)      # -> SAVE at t=2
    for t in (3, 4, 5, MIN_HOLD_MS + 1, MIN_HOLD_MS + 2):
        emit_eval(out, e, LinkMetrics(rssi_db=-130.0), t)     # -> BOOST
    return out


@scenario("mid_when_no_signal")
def s_mid():
    # Ambiguous metrics (not strong, not weak) stay MID forever.
    e = LinkAdaptationEngine()
    out = []
    for t in (0, 1, 2, 3):
        emit_eval(out, e, LinkMetrics(rssi_db=-115.0, snr_db=2.0, etx=2.0,
                                      samples=10), t)
    return out


@scenario("non_canonical_start_preserved")
def s_non_canonical():
    # Provisioned SF10/+14 is not a canonical point: mode_of -> MID, and the
    # engine keeps it until metrics justify a change. The leading OP_RESET
    # puts the replay engine at the same provisioned start point.
    e = LinkAdaptationEngine(sf=10, power=14)
    out = [dict(type=OP_RESET, rssi=0.0, snr=0.0, etx=0.0, retries=0,
                samples=0, nowMs=0, changed=0, sf=10, power=14,
                mode=int(mode_of(10, 14)))]
    for t in (0, 1):
        emit_eval(out, e, LinkMetrics(rssi_db=-115.0, snr_db=2.0, etx=2.0), t)
    # Then a strong link drives it to the canonical SAVE point.
    for t in (2, 3, 4):
        emit_eval(out, e, LinkMetrics(rssi_db=-90.0), t)
    return out


@scenario("reset_restores_operating_point")
def s_reset():
    e = LinkAdaptationEngine()
    out = []
    for t in (0, 1, 2):
        emit_eval(out, e, LinkMetrics(rssi_db=-130.0), t)      # -> BOOST
    e.reset(7, 14)
    out.append(dict(type=OP_RESET, rssi=0.0, snr=0.0, etx=0.0, retries=0,
                    samples=0, nowMs=0, changed=0, sf=7, power=14,
                    mode=int(mode_of(7, 14))))
    for t in (3, 4):
        emit_eval(out, e, LinkMetrics(), t)                     # stays at 7/14
    return out


def build_header():
    lines = []
    lines.append("// GENERATED FILE - DO NOT HAND-EDIT.")
    lines.append("// Source: tests/link_adaptation_parity/generate_fixtures.py,")
    lines.append("// which runs simulation/link_adaptation.py (the source of truth)")
    lines.append("// and records its decisions. Regenerate with:")
    lines.append("//   python tests/link_adaptation_parity/generate_fixtures.py")
    lines.append("#ifndef LINK_ADAPTATION_FIXTURES_H")
    lines.append("#define LINK_ADAPTATION_FIXTURES_H")
    lines.append("")
    lines.append("#include <cstdint>")
    lines.append("")
    lines.append("namespace linkadapt_fixtures {")
    lines.append("")
    lines.append("enum OpType { OP_EVAL = 0, OP_RESET = 1 };")
    lines.append("")
    lines.append("struct FixtureOp {")
    lines.append("    uint8_t type;")
    lines.append("    float   rssi;")
    lines.append("    float   snr;")
    lines.append("    float   etx;")
    lines.append("    int     retries;")
    lines.append("    int     samples;")
    lines.append("    uint32_t nowMs;")
    lines.append("    uint8_t changed;   // expected 'operating point changed'")
    lines.append("    uint8_t sf;        // expected SF after the op")
    lines.append("    int8_t  power;     // expected TX power (dBm) after the op")
    lines.append("    uint8_t mode;      // expected mode after the op")
    lines.append("};")
    lines.append("")
    lines.append("struct Scenario {")
    lines.append("    const char* name;")
    lines.append("    const FixtureOp* ops;")
    lines.append("    int count;")
    lines.append("};")
    lines.append("")

    scenario_defs = []
    scenario_records = []
    for name in sorted(SCENARIOS):
        ops = SCENARIOS[name]()
        arr_name = f"kOps_{name}"
        scenario_defs.append(f"const FixtureOp {arr_name}[] = {{")
        for op in ops:
            scenario_defs.append(
                f"    {{ {op['type']}, {op['rssi']}f, {op['snr']}f, {op['etx']}f, "
                f"{op['retries']}, {op['samples']}, {op['nowMs']}u, "
                f"{op['changed']}, {op['sf']}, {op['power']}, {op['mode']} }},")
        scenario_defs.append("};")
        scenario_defs.append("")
        scenario_records.append(f'    {{ "{name}", {arr_name}, '
                                f"{len(ops)} }},")
        print(f"  {name}: {len(ops)} ops")

    lines.append("// Scenario op arrays")
    lines.append("")
    lines.extend(scenario_defs)
    lines.append("const Scenario kScenarios[] = {")
    lines.extend(scenario_records)
    lines.append("};")
    lines.append("")
    lines.append("const int kScenarioCount = "
                 f"{len(SCENARIOS)};")
    lines.append("")
    lines.append("} // namespace linkadapt_fixtures")
    lines.append("")
    lines.append("#endif // LINK_ADAPTATION_FIXTURES_H")
    return "\n".join(lines)


def main():
    os.makedirs(FIXTURES_DIR, exist_ok=True)
    print("Generating link-adaptation parity fixtures from "
          "simulation/link_adaptation.py ...")
    header = build_header()
    hpp_path = os.path.join(FIXTURES_DIR, "link_adaptation_fixtures.hpp")
    with open(hpp_path, "w", encoding="utf-8") as f:
        f.write(header)

    # JSON human-readable copy.
    payload = {}
    for name in sorted(SCENARIOS):
        payload[name] = SCENARIOS[name]()
    json_path = os.path.join(FIXTURES_DIR, "link_adaptation_fixtures.json")
    with open(json_path, "w", encoding="utf-8") as f:
        json.dump(payload, f, indent=2)
    print(f"Wrote {hpp_path}")
    print(f"Wrote {json_path}")


if __name__ == "__main__":
    main()
