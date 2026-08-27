#!/usr/bin/env python3
"""Generate FADCR parity fixtures from the simulator (source of truth).

Parity proof: simulator FADCR == firmware FADCR.

The simulator (simulation/fadcr.py) is the repository's FADCR engine. This
script runs deterministic scenarios through the simulator's FadcrRouter and
emits:
  fixtures/fadcr_fixtures.hpp  - C++ header: op sequences + the sim-computed
                                 expected decisions (compiled into the native
                                 test suite, which replays them against the
                                 firmware router and must reproduce them)
  fixtures/fadcr_fixtures.json - human-readable copy of the same data

Regenerate whenever the simulator routing behavior legitimately changes, then
re-run the native suite (the firmware must still match) and
tests/fadcr_parity/run_parity.py (which diffs this output against the
committed fixture).

Usage:  python tests/fadcr_parity/generate_fixtures.py
"""
import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "simulation"))
from fadcr import FadcrRouter  # noqa: E402  (source of truth)

FIXTURES_DIR = os.path.join(os.path.dirname(__file__), "fixtures")

# Op types — MUST stay in sync with the enum in fadcr_fixtures.hpp / the
# replay in firmware/test/test_native.cpp.
OP_OBSERVE, OP_LEARN, OP_SELECT, OP_FAILOVER, OP_PREDICT, OP_ETX, OP_EXPIRE, OP_ROUTES = range(8)

SCENARIOS = {}


def scenario(name):
    """Decorator: register a scenario builder (list of op dicts)."""
    def wrap(fn):
        SCENARIOS[name] = fn
        return fn
    return wrap


def simulate_ops(ops):
    """Run op dicts through the simulator's FadcrRouter, emitting the fixture
    records with expected values filled in by the simulator itself."""
    r = FadcrRouter("PARITY")
    out = []
    for op in ops:
        t = op["t"]
        if t == "observe":
            r.observe_link(op["n"], op["s"])
            out.append(dict(type=OP_OBSERVE, a=op["n"], b="", c="", d="",
                            f1=1.0 if op["s"] else 0.0, f2=0.0, f3=0.0,
                            nowS=op.get("now", 0.0)))
        elif t == "learn":
            r.learn_route(op["gw"], op["nh"], op["etx"], op["now"],
                          rssi_dbm=op.get("rssi", -120.0),
                          hop_count=op.get("hops", 1))
            out.append(dict(type=OP_LEARN, a=op["gw"], b=op["nh"], c="", d="",
                            f1=op["etx"], f2=float(op.get("hops", 1)),
                            f3=op.get("rssi", -120.0), nowS=op["now"]))
        elif t == "select":
            route = r.select_route(op["gw"], op["now"], op["alive"])
            out.append(dict(type=OP_SELECT, a=op["gw"], b=",".join(op["alive"]),
                            c=route.next_hop if route else "", d="",
                            f1=0.0, f2=0.0, f3=0.0, nowS=op["now"]))
        elif t == "failover":
            route = r.failover(op["gw"], op["now"], op["alive"], op["cur"])
            out.append(dict(type=OP_FAILOVER, a=op["gw"], b=",".join(op["alive"]),
                            c=route.next_hop if route else "", d=op["cur"],
                            f1=0.0, f2=0.0, f3=0.0, nowS=op["now"]))
        elif t == "predict":
            pred = r.predict_link_degradation_s(op["n"], op["now"])
            out.append(dict(type=OP_PREDICT, a=op["n"], b="", c="", d="",
                            f1=1.0 if pred is not None else 0.0,
                            f2=float(pred) if pred is not None else 0.0,
                            f3=0.0, nowS=op["now"]))
        elif t == "etx":
            out.append(dict(type=OP_ETX, a=op["n"], b="", c="", d="",
                            f1=r.link_etx(op["n"]), f2=0.0, f3=0.0,
                            nowS=op.get("now", 0.0)))
        elif t == "expire":
            removed = r.expire_routes(op["now"])
            out.append(dict(type=OP_EXPIRE, a="", b="", c="", d="",
                            f1=float(removed), f2=0.0, f3=0.0, nowS=op["now"]))
        elif t == "routes":
            rs = r.routes.get(op["gw"], [])
            summary = ",".join("%s:%.6f" % (x.next_hop, x.cost) for x in rs)
            out.append(dict(type=OP_ROUTES, a=op["gw"], b="", c="", d="",
                            summary=summary,
                            f1=0.0, f2=0.0, f3=0.0, nowS=op.get("now", 0.0)))
        else:
            raise ValueError("unknown op: %r" % (t,))
    return out


@scenario("S1 link ETX (mirrors test_link_quality_etx)")
def s1():
    ops = []
    for _ in range(20):
        ops.append(dict(t="observe", n="N1", s=True))
    ops.append(dict(t="etx", n="N1", now=0.0))            # ~1.0 after 20 successes
    for _ in range(20):
        ops.append(dict(t="observe", n="N2", s=False))
    ops.append(dict(t="etx", n="N2", now=0.0))            # saturated at ETX_MAX
    return ops


@scenario("S2 degradation prediction (mirrors test_degradation_prediction)")
def s2():
    ops = []
    # Declining link: 3 successes then failures -> positive prediction.
    for i in range(12):
        ops.append(dict(t="observe", n="D1", s=(i < 3), now=float(i)))
    ops.append(dict(t="predict", n="D1", now=0.0))
    # Healthy stable link -> no prediction.
    for i in range(12):
        ops.append(dict(t="observe", n="D2", s=True, now=float(i)))
    ops.append(dict(t="predict", n="D2", now=0.0))
    # Already-degraded link -> prediction 0.0 (immediate).
    for i in range(12):
        ops.append(dict(t="observe", n="D3", s=False, now=float(i)))
    ops.append(dict(t="predict", n="D3", now=0.0))
    # Declining but NOT yet degraded: 14 successes then 4 failures keeps
    # p_success ~0.41 (ETX ~2.44 < 3.0) with a positive trend -> a finite,
    # positive prediction (exercises the extrapolation math, not just the
    # already-degraded 0.0 case).
    for i in range(14):
        ops.append(dict(t="observe", n="D4", s=True, now=float(i)))
    for i in range(4):
        ops.append(dict(t="observe", n="D4", s=False, now=float(14 + i)))
    ops.append(dict(t="predict", n="D4", now=0.0))
    return ops


@scenario("S3 route cache, selection, expiry, failover (mirrors test_route_cache_and_selection)")
def s3():
    ops = [
        dict(t="learn", gw="GATEWAY", nh="BB03", etx=1.2, now=0.0, rssi=-75.0),
        dict(t="learn", gw="GATEWAY", nh="BB04", etx=2.5, now=0.0, rssi=-90.0),
        dict(t="select", gw="GATEWAY", now=0.0, alive=["BB03", "BB04"]),        # BB03
        dict(t="select", gw="GATEWAY", now=2000.0, alive=["BB03"]),             # expired -> none
        dict(t="expire", now=2000.0),                                            # removes 2
        dict(t="learn", gw="GATEWAY", nh="BB03", etx=1.2, now=3000.0, rssi=-75.0),
        dict(t="learn", gw="GATEWAY", nh="BB04", etx=2.5, now=3000.0, rssi=-90.0),
        dict(t="failover", gw="GATEWAY", now=3000.0, alive=["BB04"], cur="BB03"),  # BB04
        dict(t="failover", gw="GATEWAY", now=3000.0, alive=[], cur="BB03"),        # none
        # Refresh must not duplicate the BB03 entry.
        dict(t="learn", gw="GATEWAY", nh="BB03", etx=1.1, now=3500.0, rssi=-70.0),
        # Tie-break: same cost (2.5+0.5), higher RSSI sorts first (BB05 before BB04).
        dict(t="learn", gw="GATEWAY", nh="BB05", etx=2.5, now=3500.0, rssi=-70.0),
        dict(t="routes", gw="GATEWAY", now=3500.0),
        dict(t="select", gw="GATEWAY", now=3500.0, alive=["BB03", "BB04", "BB05"]),  # BB03 (lowest cost)
    ]
    return ops


@scenario("S4 advertisement cost accumulation (mirrors test_route_learn_advertisement_cost)")
def s4():
    ops = [
        # Advertised accumulated cost 3.0 from BB03 plus local link ETX 1.5,
        # 2 hops -> cost = 4.5 + 0.5*2 = 5.5.
        dict(t="learn", gw="GATEWAY", nh="BB03", etx=3.0 + 1.5, now=0.0, hops=2),
        dict(t="select", gw="GATEWAY", now=0.0, alive=["BB03"]),
        dict(t="routes", gw="GATEWAY", now=0.0),
    ]
    return ops


@scenario("S5 two-path selection + failover + prediction (demo-style, deterministic)")
def s5():
    ops = []
    for _ in range(6):
        ops.append(dict(t="observe", n="BB03", s=True, now=0.0))
    # Deterministic lossy link: alternating success/failure.
    for i in range(6):
        ops.append(dict(t="observe", n="BB04", s=(i % 2 == 0), now=0.0))
    ops.append(dict(t="etx", n="BB03", now=0.0))
    ops.append(dict(t="etx", n="BB04", now=0.0))
    ops.append(dict(t="learn", gw="GATEWAY", nh="BB03", etx=0.0, now=0.0, rssi=-75.0))
    ops.append(dict(t="learn", gw="GATEWAY", nh="BB04", etx=0.0, now=0.0, rssi=-95.0))
    # NOTE: etx=0.0 above is a placeholder; the generator below rewrites it to
    # the simulator's current link ETX so both sides see identical costs.
    ops.append(dict(t="predict", n="BB04", now=0.0))
    return ops


@scenario("S6 bounded route cache (sim ROUTE_CACHE_MAX=16 drop-worst)")
def s6():
    ops = []
    for i in range(18):
        nh = "BB%02d" % i
        ops.append(dict(t="learn", gw="GATEWAY", nh=nh, etx=1.0 + i, now=0.0))
    ops.append(dict(t="routes", gw="GATEWAY", now=0.0))
    return ops


def rewrite_s5(ops):
    """S5 learns routes with the links' *current* ETX (like the sim demo)."""
    r = FadcrRouter("PARITY")
    for op in ops:
        if op["t"] == "observe":
            r.observe_link(op["n"], op["s"])
    for op in ops:
        if op["t"] == "learn":
            op["etx"] = r.link_etx(op["nh"])


def main():
    os.makedirs(FIXTURES_DIR, exist_ok=True)
    all_fixtures = {}
    for name, builder in SCENARIOS.items():
        ops = builder()
        if name.startswith("S5"):
            rewrite_s5(ops)
        all_fixtures[name] = simulate_ops(ops)

    # ---- C++ header --------------------------------------------------------
    lines = []
    lines.append("// GENERATED by tests/fadcr_parity/generate_fixtures.py - DO NOT EDIT BY HAND.")
    lines.append("// Regenerate: python tests/fadcr_parity/generate_fixtures.py")
    lines.append("// Expected values are computed by running the SIMULATOR (simulation/fadcr.py),")
    lines.append("// the source of truth for FADCR. The native suite replays these ops against the")
    lines.append("// firmware router (firmware/src/fadcr_router.h) and must reproduce every decision.")
    lines.append("#ifndef FADCR_FIXTURES_H")
    lines.append("#define FADCR_FIXTURES_H")
    lines.append("#include <cstdint>")
    lines.append("")
    lines.append("namespace fadcr_fixtures {")
    lines.append("enum OpType { OP_OBSERVE=0, OP_LEARN=1, OP_SELECT=2, OP_FAILOVER=3,")
    lines.append("              OP_PREDICT=4, OP_ETX=5, OP_EXPIRE=6, OP_ROUTES=7 };")
    lines.append("")
    lines.append("struct FixtureOp {")
    lines.append("    uint8_t type;")
    lines.append("    char a[16]; char b[64]; char c[64]; char d[16];")
    lines.append("    char summary[256];   // OP_ROUTES expected route list")
    lines.append("    double f1; double f2; double f3;")
    lines.append("    double nowS;")
    lines.append("};")
    lines.append("")

    def cstr(s):
        return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'

    def cdouble(v):
        return repr(float(v))

    for idx, (name, fixtures) in enumerate(all_fixtures.items(), start=1):
        lines.append("static const FixtureOp kScenario%d[] = {" % idx)
        for f in fixtures:
            lines.append("    {%d, {%s}, {%s}, {%s}, {%s}, {%s}, %s, %s, %s, %s}," % (
                f["type"],
                cstr(f["a"]), cstr(f["b"]), cstr(f["c"]), cstr(f["d"]),
                cstr(f.get("summary", "")),
                cdouble(f["f1"]), cdouble(f["f2"]), cdouble(f["f3"]),
                cdouble(f["nowS"])))
        lines.append("};")
        lines.append("")

    lines.append("struct Scenario { const char* name; const FixtureOp* ops; int count; };")
    lines.append("static const Scenario kScenarios[] = {")
    for idx, (name, fixtures) in enumerate(all_fixtures.items(), start=1):
        lines.append("    {%s, kScenario%d, (int)(sizeof(kScenario%d)/sizeof(kScenario%d[0]))}," % (
            cstr(name), idx, idx, idx))
    lines.append("};")
    lines.append("static const int kScenarioCount = (int)(sizeof(kScenarios)/sizeof(kScenarios[0]));")
    lines.append("} // namespace fadcr_fixtures")
    lines.append("#endif // FADCR_FIXTURES_H")
    header_path = os.path.join(FIXTURES_DIR, "fadcr_fixtures.hpp")
    with open(header_path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(lines) + "\n")

    # ---- JSON copy (human-readable) ----------------------------------------
    json_path = os.path.join(FIXTURES_DIR, "fadcr_fixtures.json")
    with open(json_path, "w", encoding="utf-8", newline="\n") as fh:
        json.dump(all_fixtures, fh, indent=1, sort_keys=True)

    total = sum(len(f) for f in all_fixtures.values())
    print("Wrote %s (%d scenarios, %d ops) and %s" % (
        header_path, len(all_fixtures), total, json_path))
    for name, fixtures in all_fixtures.items():
        print("  %-70s %3d ops" % (name, len(fixtures)))


if __name__ == "__main__":
    main()
