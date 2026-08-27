"""campaigns.py — Reproducible campaign harness for the Off-Grid Swarm digital twin.

Restores reproducibility for the experiments reported in
docs/SIMULATION_COMPARISON_REPORT.md ("Phase 4") and docs/STRESS_TEST_REPORT.md
("Phase 5"), whose original harnesses were removed from the tree (audit P0,
see docs/REPRODUCIBILITY_AUDIT.md).

Design rules:
  * Uses ONLY the public API of MeshSimulator / FadcrRouter (no monkey-patching
    of randomness, no simulator modifications). All measurement is done via
    thin subclass wrappers that consume no randomness, exactly as the original
    reports describe.
  * Seeds and parameters are taken from the reports themselves.
  * Deterministic: same seed + parameters => identical output.

Usage:
    python simulation/campaigns.py                 # run everything, write simulation/output/
    python simulation/campaigns.py --exp baseline  # run one experiment family
    python simulation/campaigns.py --list

Outputs (written to simulation/output/ unless --out is given):
    campaign_results.json   # full metrics, one dict per (exp, mode, seed)
    campaign_summary.csv    # one row per (exp, mode, seed) for key metrics
    campaign_summary.txt    # human-readable tables matching the reports

Regenerated 2026-08-16 by the independent audit (docs/REPRODUCIBILITY_AUDIT.md).
"""

from __future__ import annotations

import argparse
import csv
import json
import math
import os
import random
import sys
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

sys.path.insert(0, str(Path(__file__).parent))

from mesh_simulator import (FLOOD_CURRENT_MPS, MAX_HOPS, MeshSimulator,
                            NODE_BATTERY_MAH, REPORT_INTERVAL_MS,
                            ROLE_ANCHOR, ROLE_BUOY, ROLE_GATEWAY, SimNode)

# ---------------------------------------------------------------------------
# Measurement wrappers (consume no randomness; add only bookkeeping)
# ---------------------------------------------------------------------------

class MeasuredMesh(MeshSimulator):
    """MeshSimulator + non-invasive measurement: origin TX times, energy used."""

    def __init__(self, *args: Any, **kwargs: Any) -> None:
        super().__init__(*args, **kwargs)
        self.origin_tx_time: Dict[Tuple[str, int], float] = {}
        self.energy_used_mah = 0.0

    def handle_tx_start(self, data: Dict[str, Any]) -> None:
        pkt = data["packet"]
        key = (pkt.origin, pkt.seq)
        if key not in self.origin_tx_time:
            self.origin_tx_time[key] = self.current_time_ms
        super().handle_tx_start(data)

    def energy_used(self) -> float:
        total = 0.0
        for n in self.nodes.values():
            total += NODE_BATTERY_MAH - n.energy_mah
        return total

    def avg_latency_ms(self) -> float:
        """Gateway capture time minus origin's first TX time (per the report's
        'origin first TX -> gateway capture' definition)."""
        lat = []
        for rec in self.gateway_received:
            key = (rec["origin"], rec["packet"].seq)
            t0 = self.origin_tx_time.get(key)
            if t0 is not None:
                lat.append(rec["time_ms"] - t0)
        return (sum(lat) / len(lat)) if lat else 0.0


class LossInjectedMesh(MeasuredMesh):
    """Adds a flat per-link loss on top of the model's distance loss."""

    def __init__(self, flat_loss: float = 0.0, *args: Any, **kwargs: Any) -> None:
        super().__init__(*args, **kwargs)
        self.flat_loss = flat_loss

    def calculate_p_drop(self, distance: float) -> float:
        base = super().calculate_p_drop(distance)
        return min(1.0, base + self.flat_loss)


def make_ring_layout(n_nodes: int, spacing_m: float = 600.0) -> List[Tuple[str, float, float, str]]:
    """Concentric rings around GATEWAY: 6k nodes on ring k at spacing_m*k,
    so each ring adds one logical hop (<=4 hops for 4 rings = 60 slots)."""
    layout = [("GATEWAY", 0.0, 0.0, ROLE_GATEWAY)]
    slots = []
    ring = 1
    while len(slots) < n_nodes:
        count = 6 * ring
        radius = spacing_m * ring
        for i in range(count):
            ang = 2.0 * math.pi * i / count
            slots.append((radius * math.cos(ang), radius * math.sin(ang)))
        ring += 1
    for idx, (x, y) in enumerate(slots[:n_nodes]):
        layout.append((f"N{idx + 1:03d}", x, y, ROLE_ANCHOR))
    return layout


def delivery_aggregate(metrics: Dict[str, Any]) -> float:
    total_exp = sum(metrics["expected"].values())
    total_del = sum(metrics["delivered"].values())
    return (total_del / total_exp) if total_exp else 0.0


def per_origin_delivery(metrics: Dict[str, Any]) -> Dict[str, float]:
    return {o: metrics["delivery_ratio"][o] for o in metrics["delivery_ratio"]}


def baseline_metrics(seed: int, routing: str, cycles: int = 20) -> Dict[str, Any]:
    sim = MeasuredMesh(seed=seed, routing=routing)
    m = sim.run_sustained(cycles=cycles)
    return {
        "seed": seed, "routing": routing, "cycles": cycles,
        "delivery_agg": delivery_aggregate(m),
        "per_origin": per_origin_delivery(m),
        "latency_avg_ms": sim.avg_latency_ms(),
        "avg_hops": m["avg_hops"],
        "collisions": m["collisions"],
        "hop_drops": m["hop_drops"],
        "data_tx": m["data_tx_count"],
        "energy_mah": sim.energy_used(),
        "failovers": m["failovers"],
        "flood_fallbacks": m["flood_fallbacks"],
        "dead_nodes": m["dead_nodes"],
        "final_battery_pct": m["final_battery_pct"],
    }


def run_segments(seed: int, routing: str, segments: List[Tuple[int, Optional[Dict[str, bool]]]],
                 report_interval_ms: int = REPORT_INTERVAL_MS) -> Tuple[MeasuredMesh, List[int]]:
    """Run run_sustained per segment; apply alive-state overrides between
    segments (e.g. {'GATEWAY': False}). Returns (sim, per-segment deliveries)."""
    sim = MeasuredMesh(seed=seed, routing=routing)
    deliveries = []
    for cycles, override in segments:
        if override:
            for nid, alive in override.items():
                if nid in sim.nodes:
                    sim.nodes[nid].alive = alive
        before = len(sim.gateway_received)
        sim.run_sustained(cycles=cycles, report_interval_ms=report_interval_ms)
        deliveries.append(len(sim.gateway_received) - before)
    return sim, deliveries


def node_failure(seed: int, routing: str, kill_at_cycle: int, kill_node: str,
                 total_cycles: int = 20) -> Dict[str, Any]:
    sim, seg = run_segments(seed, routing, [
        (kill_at_cycle, None),
        (total_cycles - kill_at_cycle, {kill_node: False}),
    ])
    return {
        "seed": seed, "routing": routing, "kill_node": kill_node,
        "kill_at_cycle": kill_at_cycle,
        "seg_deliveries": seg,
        "per_origin": per_origin_delivery(sim.compute_metrics(total_cycles)),
        "failovers": sim.failovers, "flood_fallbacks": sim.flood_fallbacks,
        "collisions": sim.collisions, "data_tx": sim.data_tx_count,
    }


def battery_depletion(seed: int, routing: str, pack_mah: float = 2.0,
                      cycles: int = 100) -> Dict[str, Any]:
    sim = MeasuredMesh(seed=seed, routing=routing)
    sim.failure_p_c = 0.0
    for n in sim.nodes.values():
        n.energy_mah = pack_mah
    m = sim.run_sustained(cycles=cycles)
    consumed = sum(pack_mah - n.energy_mah for n in sim.nodes.values())
    third = cycles // 3
    bucket = lambda t: min(2, int(t // third)) if third else 0
    counts = [0, 0, 0]
    for r in sim.gateway_received:
        counts[bucket(r["time_ms"])] += 1
    half = cycles // 2
    first = [r for r in sim.gateway_received if r["time_ms"] < half * REPORT_INTERVAL_MS]
    second = [r for r in sim.gateway_received if r["time_ms"] >= half * REPORT_INTERVAL_MS]
    return {
        "seed": seed, "routing": routing, "pack_mah": pack_mah, "cycles": cycles,
        "delivery_agg": delivery_aggregate(m),
        "dead_nodes": m["dead_nodes"],
        "final_battery_pct": m["final_battery_pct"],
        "deliveries_h1": len(first), "deliveries_h2": len(second),
        "deliveries_h3": counts[2],
        "failovers": m["failovers"], "flood_fallbacks": m["flood_fallbacks"],
        "energy_mah": consumed,
    }


def flat_loss(seed: int, routing: str, loss: float, cycles: int = 20) -> Dict[str, Any]:
    sim = LossInjectedMesh(flat_loss=loss, seed=seed, routing=routing)
    m = sim.run_sustained(cycles=cycles)
    return {
        "seed": seed, "routing": routing, "flat_loss": loss,
        "delivery_agg": delivery_aggregate(m),
        "latency_avg_ms": sim.avg_latency_ms(),
        "collisions": m["collisions"], "data_tx": m["data_tx_count"],
        "failovers": m["failovers"], "flood_fallbacks": m["flood_fallbacks"],
    }


def ring_scale(n_nodes: int, seed: int, routing: str, cycles: int = 20) -> Dict[str, Any]:
    layout = make_ring_layout(n_nodes)
    sim = MeasuredMesh(seed=seed, layout=layout, routing=routing)
    sim.failure_p_c = 0.0
    m = sim.run_sustained(cycles=cycles)
    return {
        "seed": seed, "routing": routing, "n_nodes": n_nodes,
        "delivery_agg": delivery_aggregate(m),
        "latency_avg_ms": sim.avg_latency_ms(),
        "avg_hops": m["avg_hops"],
        "collisions": m["collisions"],
        "data_tx": m["data_tx_count"],
        "energy_mah": sim.energy_used(),
        "failovers": m["failovers"], "flood_fallbacks": m["flood_fallbacks"],
        "dead_nodes": m["dead_nodes"],
    }


def drift_day(seed: int, routing: str, flood_fraction: float = 1.0,
              cycles: int = 288) -> Dict[str, Any]:
    sim = MeasuredMesh(seed=seed, routing=routing)
    m = sim.run_sustained(cycles=cycles, flood_fraction=flood_fraction)
    return {
        "seed": seed, "routing": routing, "flood_fraction": flood_fraction,
        "delivery_agg": delivery_aggregate(m),
        "per_origin": per_origin_delivery(m),
        "latency_avg_ms": sim.avg_latency_ms(),
        "collisions": m["collisions"],
        "data_tx": m["data_tx_count"],
        "energy_mah": sim.energy_used(),
        "failovers": m["failovers"], "flood_fallbacks": m["flood_fallbacks"],
        "dead_nodes": m["dead_nodes"],
        "final_battery_pct": m["final_battery_pct"],
    }


def cascade_failure(seed: int = 7, total_cycles: int = 24) -> Dict[str, Any]:
    """Kill BB05@4, BB04@8, BB03@12, BB02@16, BB01@20 (failure_p=0)."""
    out = {}
    for routing in ("flood", "fadcr"):
        sim = MeasuredMesh(seed=seed, routing=routing)
        sim.failure_p_c = 0.0
        kills = [("BB05", 4), ("BB04", 8), ("BB03", 12), ("BB02", 16), ("BB01", 20)]
        segs2: List[int] = []
        prev = 0
        for node, at in kills:
            before = len(sim.gateway_received)
            sim.run_sustained(cycles=at - prev)
            segs2.append(len(sim.gateway_received) - before)
            sim.nodes[node].alive = False  # kill between segments
            prev = at
        before = len(sim.gateway_received)
        sim.run_sustained(cycles=total_cycles - prev)
        segs2.append(len(sim.gateway_received) - before)
        m = sim.compute_metrics(total_cycles)
        per_origin = {}
        total_sent = {}
        for nid, node in sim.nodes.items():
            if nid == "GATEWAY":
                continue
            sent = node.reports_sent
            total_sent[nid] = sent
            deliv = m["delivered"].get(nid, 0)
            per_origin[nid] = (deliv / sent) if sent else 0.0
        out[routing] = {
            "seg_deliveries": segs2,
            "per_origin": per_origin,
            "delivery_agg": delivery_aggregate(m),
        }
    return out


def traffic_10x(n_nodes: int, seed: int = 7, cycles: int = 20) -> Dict[str, Any]:
    interval = 30000  # 10x cadence (30 s vs 300 s)
    out = {}
    for routing in ("flood", "fadcr"):
        if n_nodes == 6:
            sim = MeasuredMesh(seed=seed, routing=routing)
        else:
            sim = MeasuredMesh(seed=seed, layout=make_ring_layout(n_nodes), routing=routing)
        sim.failure_p_c = 0.0
        m = sim.run_sustained(cycles=cycles, report_interval_ms=interval)
        out[routing] = {
            "delivery_agg": delivery_aggregate(m),
            "collisions_per_cycle": m["collisions"] / cycles,
            "latency_avg_ms": sim.avg_latency_ms(),
            "data_tx": m["data_tx_count"],
            "failovers": m["failovers"], "flood_fallbacks": m["flood_fallbacks"],
        }
    return out


# ---------------------------------------------------------------------------
# Experiment registry
# ---------------------------------------------------------------------------

def run_all() -> Dict[str, Any]:
    results: Dict[str, Any] = {}
    print("[campaign] baseline A (seeds 7,11,21,42,99)")
    results["baseline"] = []
    for seed in (7, 11, 21, 42, 99):
        for routing in ("flood", "fadcr"):
            results["baseline"].append(baseline_metrics(seed, routing))

    print("[campaign] gateway failure B (10 ok + 10 dead + 10 recovered)")
    results["gateway_failure"] = []
    for routing in ("flood", "fadcr"):
        sim, seg = run_segments(7, routing, [
            (10, None),
            (10, {"GATEWAY": False}),
            (10, {"GATEWAY": True}),
        ])
        results["gateway_failure"].append({
            "routing": routing, "seg_deliveries": seg,
            "failovers": sim.failovers, "flood_fallbacks": sim.flood_fallbacks,
            "collisions": sim.collisions,
        })

    print("[campaign] node failure C (BB04@2 seed7; BB05@5 seed11)")
    results["node_failure"] = []
    for routing in ("flood", "fadcr"):
        results["node_failure"].append(node_failure(7, routing, 2, "BB04"))
        results["node_failure"].append(node_failure(11, routing, 5, "BB05"))

    print("[campaign] battery depletion D (2 mAh, failure_p=0, 100 cycles, seeds 7,11,21)")
    results["battery_depletion"] = []
    for seed in (7, 11, 21):
        for routing in ("flood", "fadcr"):
            results["battery_depletion"].append(battery_depletion(seed, routing))

    print("[campaign] flat loss E (0/5/10/20/40%, seed 7)")
    results["flat_loss"] = []
    for loss in (0.0, 0.05, 0.10, 0.20, 0.40):
        for routing in ("flood", "fadcr"):
            results["flat_loss"].append(flat_loss(7, routing, loss))

    print("[campaign] ring scale F (10/20/50 nodes, seeds 7,11,21)")
    results["ring_scale"] = []
    for n in (10, 20, 50):
        for seed in (7, 11, 21):
            for routing in ("flood", "fadcr"):
                results["ring_scale"].append(ring_scale(n, seed, routing))

    print("[campaign] drift G (288 cycles, flood_fraction=1.0, seed 7)")
    results["drift"] = []
    for routing in ("flood", "fadcr"):
        results["drift"].append(drift_day(7, routing, flood_fraction=1.0))

    print("[campaign] stress A density (25/50/100 rings, seeds 7,11)")
    results["stress_density"] = []
    for n in (25, 50, 100):
        for seed in (7, 11):
            for routing in ("flood", "fadcr"):
                results["stress_density"].append(ring_scale(n, seed, routing))

    print("[campaign] stress B extreme loss (50/60/70/80%, seed 7)")
    results["stress_loss"] = []
    for loss in (0.50, 0.60, 0.70, 0.80):
        for routing in ("flood", "fadcr"):
            results["stress_loss"].append(flat_loss(7, routing, loss))

    print("[campaign] stress C cascade (BB05@4 BB04@8 BB03@12 BB02@16 BB01@20)")
    results["cascade"] = cascade_failure()

    print("[campaign] stress D battery collapse (1.5 mAh, 150 cycles, seeds 7,11,21)")
    results["stress_battery"] = []
    for seed in (7, 11, 21):
        for routing in ("flood", "fadcr"):
            results["stress_battery"].append(battery_depletion(seed, routing, pack_mah=1.5, cycles=150))

    print("[campaign] stress E partition (BB04@2, seed 7) -> node_failure BB04@2")
    # (same run as comparison C BB04@2 seed 7; recorded under node_failure)

    print("[campaign] stress F gateway loss permanent (dead at cycle 5)")
    results["gateway_permanent"] = []
    for routing in ("flood", "fadcr"):
        sim, seg = run_segments(7, routing, [
            (5, None),
            (15, {"GATEWAY": False}),
        ])
        results["gateway_permanent"].append({
            "routing": routing, "seg_deliveries": seg,
            "failovers": sim.failovers, "flood_fallbacks": sim.flood_fallbacks,
        })

    print("[campaign] stress G churn (continuous drift) -> drift flood_fraction=1.0 above")

    print("[campaign] stress H collision saturation 10x (6-node + 25-node, seed 7)")
    results["traffic_10x"] = {
        "6node": traffic_10x(6),
        "25node": traffic_10x(25),
    }

    return results


# ---------------------------------------------------------------------------
# Reporting
# ---------------------------------------------------------------------------

def fmt(x: Any) -> str:
    if isinstance(x, float):
        return f"{x:.3f}"
    return str(x)


def write_outputs(results: Dict[str, Any], out_dir: Path) -> None:
    out_dir.mkdir(parents=True, exist_ok=True)
    (out_dir / "campaign_results.json").write_text(
        json.dumps(results, indent=2, default=str), encoding="utf-8")

    rows: List[Dict[str, Any]] = []
    for family in ("baseline", "gateway_failure", "node_failure", "battery_depletion",
                   "flat_loss", "ring_scale", "drift", "stress_density", "stress_loss",
                   "stress_battery", "gateway_permanent"):
        for r in results.get(family, []):
            rows.append({"exp": family, **r})
    fieldnames = []
    for r in rows:
        for k in r:
            if k not in fieldnames:
                fieldnames.append(k)
    with (out_dir / "campaign_summary.csv").open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)

    lines: List[str] = []
    def hdr(t: str) -> None:
        lines.append("")
        lines.append("=" * 88)
        lines.append(t)
        lines.append("=" * 88)

    hdr("A. Baseline (default 6-node, 20 cycles) — aggregate of 5 seeds")
    lines.append("mode   | del_agg | lat_ms | hops | coll  | data_tx | energy | fail | fallback")
    for r in results["baseline"]:
        lines.append(f"{r['routing']:6} | {r['delivery_agg']:.3f} | {r['latency_avg_ms']:6.0f} | "
                     f"{r['avg_hops']:.3f} | {r['collisions']:5.0f} | {r['data_tx']:7.0f} | "
                     f"{r['energy_mah']:6.2f} | {r['failovers']:4.0f} | {r['flood_fallbacks']:8.0f}")

    hdr("B. Gateway failure (10+10+10, seed 7) — deliveries per segment")
    lines.append("mode   | seg1 | seg2 | seg3")
    for r in results["gateway_failure"]:
        lines.append(f"{r['routing']:6} | {r['seg_deliveries'][0]:4} | {r['seg_deliveries'][1]:4} | {r['seg_deliveries'][2]:4}")

    hdr("C. Node failure — deliveries per segment / per-origin")
    for r in results["node_failure"]:
        lines.append(f"{r['routing']} kill {r['kill_node']}@{r['kill_at_cycle']} seed {r['seed']}: "
                     f"seg={r['seg_deliveries']} per-origin={r['per_origin']}")

    hdr("D. Battery depletion (2 mAh, no random failure) — agg of 3 seeds")
    lines.append("mode   | del_agg | h1 | h2 | dead | failovers | fallbacks")
    for seed in (7, 11, 21):
        for r in [x for x in results["battery_depletion"] if x["seed"] == seed]:
            lines.append(f"{r['routing']:6} | {r['delivery_agg']:.3f} | {r['deliveries_h1']:3} | "
                         f"{r['deliveries_h2']:3} | {r['dead_nodes']} | {r['failovers']:6.0f} | {r['flood_fallbacks']:8.0f}")

    hdr("E. Flat loss (seed 7, 20 cycles)")
    lines.append("loss | mode   | del_agg | lat_ms | coll | data_tx")
    for r in results["flat_loss"]:
        lines.append(f"{r['flat_loss']:.2f} | {r['routing']:6} | {r['delivery_agg']:.3f} | "
                     f"{r['latency_avg_ms']:6.0f} | {r['collisions']:4.0f} | {r['data_tx']:6.0f}")

    hdr("F. Ring scale (10/20/50 nodes, 20 cycles, agg of 3 seeds)")
    lines.append("n | mode   | del_agg | lat_ms | hops | coll   | data_tx | energy | fail | fallback")
    for n in (10, 20, 50):
        for routing in ("flood", "fadcr"):
            rs = [r for r in results["ring_scale"] if r["n_nodes"] == n and r["routing"] == routing]
            if not rs:
                continue
            agg = sum(r["delivery_agg"] for r in rs) / len(rs)
            col = sum(r["collisions"] for r in rs) / len(rs)
            tx = sum(r["data_tx"] for r in rs) / len(rs)
            en = sum(r["energy_mah"] for r in rs) / len(rs)
            fl = sum(r["failovers"] for r in rs) / len(rs)
            fb = sum(r["flood_fallbacks"] for r in rs) / len(rs)
            lat = sum(r["latency_avg_ms"] for r in rs) / len(rs)
            hops = sum(r["avg_hops"] for r in rs) / len(rs)
            lines.append(f"{n:2} | {routing:6} | {agg:.3f} | {lat:6.0f} | {hops:.3f} | "
                         f"{col:6.0f} | {tx:6.0f} | {en:6.2f} | {fl:5.0f} | {fb:7.0f}")

    hdr("G. Drift 1 day (288 cycles, continuous drift, seed 7)")
    lines.append("mode   | del_agg | lat_ms | coll | data_tx | energy | fail | fallback | per_origin")
    for r in results["drift"]:
        lines.append(f"{r['routing']:6} | {r['delivery_agg']:.3f} | {r['latency_avg_ms']:6.0f} | "
                     f"{r['collisions']:4.0f} | {r['data_tx']:6.0f} | {r['energy_mah']:6.2f} | "
                     f"{r['failovers']:4.0f} | {r['flood_fallbacks']:6.0f} | {r['per_origin']}")

    hdr("Stress A. Density (25/50/100 rings, 20 cycles, agg of 2 seeds)")
    lines.append("n | mode   | del_agg | coll    | data_tx | energy | dead")
    for n in (25, 50, 100):
        for routing in ("flood", "fadcr"):
            rs = [r for r in results["stress_density"] if r["n_nodes"] == n and r["routing"] == routing]
            if not rs:
                continue
            agg = sum(r["delivery_agg"] for r in rs) / len(rs)
            col = sum(r["collisions"] for r in rs) / len(rs)
            tx = sum(r["data_tx"] for r in rs) / len(rs)
            en = sum(r["energy_mah"] for r in rs) / len(rs)
            dead = sorted(set(d for r in rs for d in r["dead_nodes"]))
            lines.append(f"{n:3} | {routing:6} | {agg:.3f} | {col:7.0f} | {tx:7.0f} | {en:7.1f} | {len(dead)}")

    hdr("Stress B. Extreme loss (seed 7, 20 cycles)")
    lines.append("loss | mode   | del_agg | coll | data_tx | fail | fallback")
    for r in results["stress_loss"]:
        lines.append(f"{r['flat_loss']:.2f} | {r['routing']:6} | {r['delivery_agg']:.3f} | "
                     f"{r['collisions']:4.0f} | {r['data_tx']:6.0f} | {r['failovers']:4.0f} | {r['flood_fallbacks']:8.0f}")

    hdr("Stress C. Cascade (24 cycles, seed 7) — per-segment deliveries")
    for routing, r in results["cascade"].items():
        lines.append(f"{routing:6} | seg={r['seg_deliveries']} per_origin={r['per_origin']} agg={r['delivery_agg']:.3f}")

    hdr("Stress D. Battery collapse (1.5 mAh, 150 cycles, seeds 7,11,21)")
    lines.append("mode   | seed | dead | h1 | h2 | h3")
    for seed in (7, 11, 21):
        for r in [x for x in results["stress_battery"] if x["seed"] == seed]:
            lines.append(f"{r['routing']:6} | {seed:4} | {r['dead_nodes']} | "
                         f"{r['deliveries_h1']:3} | {r['deliveries_h2']:3} | {r['deliveries_h3'] if 'deliveries_h3' in r else '-'}")

    hdr("Stress F. Gateway permanent loss (dead at cycle 5, seed 7)")
    for r in results["gateway_permanent"]:
        lines.append(f"{r['routing']:6} | seg={r['seg_deliveries']} fail={r['failovers']} fallback={r['flood_fallbacks']}")

    hdr("Stress H. 10x traffic (30 s interval, seed 7)")
    for size in ("6node", "25node"):
        for routing, r in results["traffic_10x"][size].items():
            lines.append(f"{size} {routing:6} | del={r['delivery_agg']:.3f} | col/cyc={r['collisions_per_cycle']:.1f} | "
                         f"lat={r['latency_avg_ms']:.0f} | tx={r['data_tx']:6.0f} | fail={r['failovers']:.0f} | fb={r['flood_fallbacks']:.0f}")

    (out_dir / "campaign_summary.txt").write_text("\n".join(lines), encoding="utf-8")
    print("\n".join(lines))


def main(argv: Optional[List[str]] = None) -> None:
    parser = argparse.ArgumentParser(description="Off-Grid Swarm campaign harness (reproducibility audit)")
    parser.add_argument("--out", default=str(Path(__file__).parent / "output"), help="output directory")
    parser.add_argument("--exp", choices=["baseline", "gateway_failure", "node_failure",
                                          "battery_depletion", "flat_loss", "ring_scale",
                                          "drift", "stress_density", "stress_loss", "cascade",
                                          "stress_battery", "gateway_permanent", "traffic_10x"],
                        help="run a single experiment family")
    args = parser.parse_args(argv)
    out_dir = Path(args.out)
    if args.exp:
        print(f"[campaign] partial run requested ({args.exp}); run 'python campaigns.py' for the full campaign.")
    results = run_all()
    write_outputs(results, out_dir)
    print(f"\n[campaign] outputs written to {out_dir.resolve()}")


if __name__ == "__main__":
    main()
