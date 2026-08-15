"""Assert-based test suite for the Off-Grid Swarm digital twin.

Run with plain Python (no pytest dependency):
    python simulation/test_simulator.py

Covers:
  - FADCR: link ETX learning, degradation prediction, route cache,
    selection, expiry, failover.
  - Simulator: legacy flood demo delivery, sustained-scenario metrics,
    battery depletion, buoy drift, node failure.
"""

import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))

from fadcr import ETX_DEGRADED, ETX_MAX, FadcrRouter, LinkQuality, Route
from mesh_simulator import (MAX_HOPS, FLOOD_CURRENT_MPS, MeshSimulator,
                            ROLE_ANCHOR, ROLE_BUOY, ROLE_GATEWAY)

PASS = 0
FAIL = 0


def check(name: str, cond: bool, detail: str = "") -> None:
    global PASS, FAIL
    if cond:
        PASS += 1
        print(f"  [PASS] {name}")
    else:
        FAIL += 1
        print(f"  [FAIL] {name} {detail}")


# ---------------------------------------------------------------------------
# FADCR unit tests
# ---------------------------------------------------------------------------
def test_link_quality_etx() -> None:
    print("FADCR: link quality / ETX")
    lq = LinkQuality("BB02")
    for _ in range(20):
        lq.observe(True)
    check("20 successes -> ETX near 1.0", 0.9 < lq.etx() <= 1.1, f"etx={lq.etx():.3f}")

    lq2 = LinkQuality("BB02")
    for _ in range(20):
        lq2.observe(False)
    check("20 failures -> ETX at saturation", abs(lq2.etx() - ETX_MAX) < 0.5, f"etx={lq2.etx():.3f}")
    check("degraded after failures", lq2.is_degraded())


def test_degradation_prediction() -> None:
    print("FADCR: degradation prediction")
    # Declining link (1.0 -> ~0.2) must produce a positive prediction.
    lq = LinkQuality("BB02")
    for i in range(12):
        lq.observe(success=(i < 3))
    pred = lq.predict_degradation_s(0.0)
    check("declining link predicts degradation", pred is not None, f"pred={pred}")

    # Healthy stable link produces no prediction.
    lq2 = LinkQuality("BB02")
    for _ in range(12):
        lq2.observe(True)
    check("stable healthy link predicts none", lq2.predict_degradation_s(0.0) is None)

    # Already-degraded link predicts 0.
    lq3 = LinkQuality("BB02")
    for _ in range(12):
        lq3.observe(False)
    check("degraded link predicts immediate", lq3.predict_degradation_s(0.0) == 0.0)


def test_route_cache_and_selection() -> None:
    print("FADCR: route cache, selection, expiry")
    r = FadcrRouter("BB02", random.Random(1))
    r.learn_route("GATEWAY", "BB03", link_etx=1.2, now_s=0.0, rssi_dbm=-75.0)
    r.learn_route("GATEWAY", "BB04", link_etx=2.5, now_s=0.0, rssi_dbm=-90.0)

    best = r.select_route("GATEWAY", 0.0, alive=["BB03", "BB04"])
    check("lowest-cost route selected", best is not None and best.next_hop == "BB03",
          f"next_hop={best.next_hop if best else None}")

    # Expiry: learned at t=0 with default validity 1800 s.
    check("route expired after validity", r.select_route("GATEWAY", 2000.0, alive=["BB03"]) is None)

    # Failover with primary dead (refresh both routes inside validity window).
    r.learn_route("GATEWAY", "BB03", link_etx=1.2, now_s=3000.0, rssi_dbm=-75.0)
    r.learn_route("GATEWAY", "BB04", link_etx=2.5, now_s=3000.0, rssi_dbm=-90.0)
    backup = r.failover("GATEWAY", 3000.0, alive=["BB04"], current_hop="BB03")
    check("failover picks next-best", backup is not None and backup.next_hop == "BB04")

    # No viable route -> None (caller floods).
    check("no route -> flood fallback", r.failover("GATEWAY", 3000.0, alive=[]) is None)

    # Route refresh keeps an existing next hop from duplicating.
    r.learn_route("GATEWAY", "BB03", link_etx=1.1, now_s=3500.0, rssi_dbm=-70.0)
    entries = [x.next_hop for x in r.routes["GATEWAY"]]
    check("refresh does not duplicate entries", entries.count("BB03") == 1)


def test_route_learn_advertisement_cost() -> None:
    print("FADCR: advertisement cost accumulation")
    r = FadcrRouter("BB02", random.Random(2))
    # Advertised accumulated cost 3.0 from BB03 plus local link ETX 1.5.
    r.learn_route("GATEWAY", "BB03", link_etx=3.0 + 1.5, now_s=0.0, hop_count=2)
    route = r.select_route("GATEWAY", 0.0, alive=["BB03"])
    check("cost accumulates advert + local + hop penalty",
          route is not None and route.cost > 4.5, f"cost={route.cost if route else None}")


# ---------------------------------------------------------------------------
# Digital twin tests
# ---------------------------------------------------------------------------
def test_legacy_flood_demo_delivery() -> None:
    print("Digital twin: legacy flood demo delivery")
    sim = MeshSimulator(seed=42)
    received = sim.run()
    check("gateway received the flood alert", len(received) > 0)
    check("alert reached within hop budget", all(r["hops"] <= MAX_HOPS + 1 for r in received))
    check("origin recorded", all(r["origin"] == "BB01" for r in received))


def test_sustained_metrics() -> None:
    print("Digital twin: sustained scenario metrics")
    sim = MeshSimulator(seed=7)
    m = sim.run_sustained(cycles=20)
    check("metrics has all origins", set(m["delivery_ratio"].keys()) == {"BB01", "BB02", "BB03", "BB04", "BB05"})
    check("ratios within [0,1]", all(0.0 <= v <= 1.0 for v in m["delivery_ratio"].values()))
    check("avg hops >= 1", m["avg_hops"] >= 1.0 or not sim.gateway_received)
    check("battery within [0,100]", all(0 <= v <= 100 for v in m["final_battery_pct"].values()))
    check("hop budget respected", all(r["hops"] <= MAX_HOPS + 1 for r in sim.gateway_received))


def test_battery_depletion_kills_node() -> None:
    print("Digital twin: battery depletion")
    # Tiny battery: the buoy must die and stop delivering.
    layout = [
        ("BUOY1", 0.0, 0.0, ROLE_BUOY),
        ("GATEWAY", 500.0, 0.0, ROLE_GATEWAY),
    ]
    sim = MeshSimulator(seed=3, layout=layout)
    sim.nodes["BUOY1"].energy_mah = 0.05  # ~7 TX at 0.0067 mAh each
    m = sim.run_sustained(cycles=50)
    dead = "BUOY1" in m["dead_nodes"] or m["final_battery_pct"]["BUOY1"] == 0
    check("small battery depletes node", dead, f"dead={m['dead_nodes']} batt={m['final_battery_pct']['BUOY1']}")
    check("deliveries stop after depletion", m["delivered"].get("BUOY1", 0) <= 7,
          f"delivered={m['delivered'].get('BUOY1', 0)}")


def test_drift_moves_buoys_not_anchors() -> None:
    print("Digital twin: buoy drift / flood current")
    layout = [
        ("B", 0.0, 0.0, ROLE_BUOY),
        ("A", 100.0, 100.0, ROLE_ANCHOR),
        ("G", 1000.0, 0.0, ROLE_GATEWAY),
    ]
    sim = MeshSimulator(seed=1, layout=layout)
    sim.flood_active_until_ms = 10_000_000  # keep flood active for the whole run
    sim.nodes["B"].apply_drift(FLOOD_CURRENT_MPS, 100.0, direction_deg=0.0)
    sim.nodes["A"].apply_drift(FLOOD_CURRENT_MPS, 100.0, direction_deg=0.0)
    check("buoy drifts downstream", sim.nodes["B"].x > 1.0, f"x={sim.nodes['B'].x}")
    check("anchor stays fixed", abs(sim.nodes["A"].x - 100.0) < 1e-9, f"x={sim.nodes['A'].x}")
    check("gateway stays fixed", abs(sim.nodes["G"].x - 1000.0) < 1e-9)


def test_node_failure_reduces_delivery() -> None:
    print("Digital twin: node failure")
    layout = [
        ("F1", 0.0, 0.0, ROLE_BUOY),
        ("R", 800.0, 0.0, ROLE_ANCHOR),
        ("G", 1600.0, 0.0, ROLE_GATEWAY),
    ]
    sim = MeshSimulator(seed=5, layout=layout)
    sim.failure_p_c = 1.0  # R fails at cycle 0
    sim.run_sustained(cycles=10)
    check("relay recorded dead", "R" in sim.dead_nodes, f"dead={sim.dead_nodes}")
    # F1 can still reach G directly at 1600 m (lossy but possible), or fail.
    check("gateway still receives some frames",
          len(sim.gateway_received) > 0 or sim.nodes["F1"].reports_sent == 0)


def test_fadcr_demo_runs() -> None:
    print("FADCR: demo output")
    from fadcr import demo
    out = demo()
    check("demo emits route and failover", "failover" in out and "GATEWAY" in out)


# ---------------------------------------------------------------------------
# FADCR Phase 1: routing-mode plumbing (packet fields, mode option, metrics)
# ---------------------------------------------------------------------------
def test_packet_fadcr_fields() -> None:
    print("FADCR Phase 1: packet fields")
    from mesh_simulator import Packet
    p = Packet("N1", "N1", 1, 0, 100, 90)
    check("next_hop defaults None", p.next_hop is None)
    check("is_adv defaults False", p.is_adv is False)

    q = Packet("N1", "N1", 2, 0, 100, 90, next_hop="N2", is_adv=True)
    check("next_hop settable", q.next_hop == "N2")
    check("is_adv settable", q.is_adv is True)

    r = q.copy()
    check("copy preserves next_hop", r.next_hop == "N2")
    check("copy preserves is_adv", r.is_adv is True)

    d = q.to_dict()
    check("to_dict carries next_hop", d.get("next_hop") == "N2")


def test_routing_mode_plumbing() -> None:
    print("FADCR Phase 1: routing-mode plumbing")
    # Constructor default remains flood.
    sim = MeshSimulator(seed=42)
    check("constructor default routing=flood", sim.routing == "flood")

    # fadcr mode accepted; invalid rejected.
    sim2 = MeshSimulator(seed=42, routing="fadcr")
    check("constructor accepts routing=fadcr", sim2.routing == "fadcr")
    try:
        MeshSimulator(seed=42, routing="bogus")
        check("invalid constructor routing rejected", False)
    except ValueError:
        check("invalid constructor routing rejected", True)

    # run_sustained overrides per call and validates.
    sim3 = MeshSimulator(seed=42)
    sim3.run_sustained(cycles=2, routing="fadcr")
    check("run_sustained overrides routing", sim3.routing == "fadcr")
    try:
        sim3.run_sustained(cycles=2, routing="bogus")
        check("invalid run_sustained routing rejected", False)
    except ValueError:
        check("invalid run_sustained routing rejected", True)


def test_routing_mode_phase1_identity() -> None:
    print("FADCR Phase 1: flood and fadcr are behaviorally identical (forwarding not yet wired)")
    a = MeshSimulator(seed=7, routing="flood")
    b = MeshSimulator(seed=7, routing="fadcr")
    ma = a.run_sustained(cycles=20)
    mb = b.run_sustained(cycles=20)
    check("identical delivery ratios", ma["delivery_ratio"] == mb["delivery_ratio"])
    check("identical collisions", ma["collisions"] == mb["collisions"])
    check("identical dead nodes", ma["dead_nodes"] == mb["dead_nodes"])
    check("identical avg hops", ma["avg_hops"] == mb["avg_hops"])
    check("metrics carry routing tag", ma["routing"] == "flood" and mb["routing"] == "fadcr")
    check("failover counter is zero in Phase 1", mb["failovers"] == 0)
    check("flood-fallback counter is zero in Phase 1", mb["flood_fallbacks"] == 0)
    check("adv counter is zero in Phase 1", mb["adv_count"] == 0)


def main() -> None:
    tests = [
        test_link_quality_etx,
        test_degradation_prediction,
        test_route_cache_and_selection,
        test_route_learn_advertisement_cost,
        test_legacy_flood_demo_delivery,
        test_sustained_metrics,
        test_battery_depletion_kills_node,
        test_drift_moves_buoys_not_anchors,
        test_node_failure_reduces_delivery,
        test_fadcr_demo_runs,
        test_packet_fadcr_fields,
        test_routing_mode_plumbing,
        test_routing_mode_phase1_identity,
    ]
    print("=" * 60)
    print("OFF-GRID SWARM SIMULATION TEST SUITE")
    print("=" * 60)
    for t in tests:
        t()
    print("=" * 60)
    print(f"{PASS} passed, {FAIL} failed")
    print("=" * 60)
    return 1 if FAIL else 0


if __name__ == "__main__":
    sys.exit(main())
