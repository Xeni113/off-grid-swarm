#!/usr/bin/env python3
"""Reproducible FADCR vs shortest-hop routing benchmark (synthetic river mesh)."""

import argparse
import csv
import json
import random
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
from simulation.fadcr import FADCR_COST_WEIGHTS, normalized_fadcr_cost


GATEWAY = 0
MAX_HOPS = 8
SEED = 20261229
DEFAULT_TRIALS = 400
RAW_EDGES = [
    (0, 1, -60, 10), (0, 2, -82, 3), (1, 3, -65, 9),
    (1, 4, -90, -4), (2, 4, -69, 8), (2, 5, -70, 6),
    (3, 5, -78, 5), (4, 5, -66, 10), (4, 6, -74, 4),
    (5, 6, -88, -2), (6, 7, -67, 8), (3, 7, -94, -6),
    (7, 8, -68, 8), (6, 8, -75, 5),
]
RESIDUAL_ENERGY = {1: .85, 2: .48, 3: .30, 4: .92, 5: .68, 6: .40, 7: .80, 8: .56}
SOURCES = (3, 5, 6, 7, 8)
PRIORITIES = (0.0, 1.0)
SCENARIOS = (
    {"id": "baseline_calm", "name": "Baseline Calm", "degraded_edges": (), "failed_nodes": (), "recovery_ms": 0},
    {"id": "monsoon_drift", "name": "Monsoon Drift & Link Degradation",
     "degraded_edges": ((1, 3), (4, 5), (6, 8)), "failed_nodes": (), "recovery_ms": 900},
    {"id": "battery_failure", "name": "Node Battery Depletion/Failure",
     "degraded_edges": (), "failed_nodes": (6,), "recovery_ms": 1400},
)
ALGORITHMS = ("fadcr", "shortest_hop", "controlled_flooding")


def build_topology():
    links = {}
    adjacency = defaultdict(list)
    for left, right, rssi, snr in RAW_EDGES:
        links[(left, right)] = (rssi, snr)
        links[(right, left)] = (rssi, snr)
        adjacency[left].append(right)
        adjacency[right].append(left)
    return links, adjacency


def enumerate_paths(adjacency, source, target=GATEWAY):
    found = []

    def visit(node, path):
        if node == target:
            found.append(tuple(path))
            return
        if len(path) - 1 >= MAX_HOPS:
            return
        for neighbor in sorted(adjacency[node]):
            if neighbor not in path:
                visit(neighbor, path + [neighbor])

    visit(source, [source])
    return found


def link_probability(metrics):
    rssi, snr = metrics
    rssi_q = min(1.0, max(0.0, (rssi + 120.0) / 80.0))
    snr_q = min(1.0, max(0.0, (snr + 20.0) / 30.0))
    quality = 0.65 * rssi_q + 0.35 * snr_q
    return 0.35 + 0.63 * quality


def shortest_hop(paths):
    return min(paths, key=lambda route: (len(route), route))


def route_energy(path):
    relays = path[1:-1]
    return sum(RESIDUAL_ENERGY[node] for node in relays) / len(relays) if relays else 1.0


def scenario_topology(scenario):
    links, adjacency = build_topology()
    energy = dict(RESIDUAL_ENERGY)
    for edge in scenario["degraded_edges"]:
        for key in (edge, edge[::-1]):
            rssi, snr = links[key]
            links[key] = (rssi - 18, snr - 8)
    failed = set(scenario["failed_nodes"])
    for node in failed:
        energy[node] = 0.0
        adjacency.pop(node, None)
    for node in list(adjacency):
        adjacency[node] = [neighbor for neighbor in adjacency[node] if neighbor not in failed]
    if scenario["id"] == "battery_failure":
        energy[5] = 0.12
        energy[4] = 0.18
    return links, adjacency, energy


def simulate_path(path, links, energy, seed):
    rng = random.Random(seed)
    latency_ms = 0.0
    delivered = True
    for edge in zip(path, path[1:]):
        latency_ms += 120.0
        if rng.random() >= link_probability(links[edge]):
            delivered = False
            break
    relay_cost = sum(0.04 / max(0.1, energy[node]) for node in path[1:-1])
    return delivered, latency_ms, max(0.04 * (len(path) - 1), relay_cost)


def simulate_flood(source, adjacency, links, seed):
    if source not in adjacency:
        return False, 0.0, 0.0, ()
    rng = random.Random(seed)
    parents = {source: None}
    queue = [source]
    transmissions = 0
    while queue:
        node = queue.pop(0)
        if node == GATEWAY:
            break
        for neighbor in sorted(adjacency[node]):
            if neighbor in parents:
                continue
            transmissions += 1
            if rng.random() < link_probability(links[(node, neighbor)]):
                parents[neighbor] = node
                queue.append(neighbor)
    if GATEWAY not in parents:
        return False, 0.0, transmissions * 0.015, ()
    path = [GATEWAY]
    while path[-1] != source:
        path.append(parents[path[-1]])
    path.reverse()
    return True, 120.0 * (len(path) - 1), transmissions * 0.015, tuple(path)


def mean_metric(rows, field, digits=2):
    values = [float(row[field]) for row in rows if row[field] not in ("", None)]
    return round(sum(values) / len(values), digits) if values else None


def simulate(trials=DEFAULT_TRIALS, seed=SEED):
    rows = []
    for scenario_index, scenario in enumerate(SCENARIOS):
        links, adjacency, energy = scenario_topology(scenario)
        for source in SOURCES:
            paths = enumerate_paths(adjacency, source)
            routes = {}
            if paths:
                routes["shortest_hop"] = shortest_hop(paths)
                routes["fadcr"] = min(
                    paths,
                    key=lambda path: (normalized_fadcr_cost(path, links, energy, 0.0, MAX_HOPS), path),
                )
            for algorithm in ALGORITHMS:
                path = routes.get(algorithm, ())
                recovery_ms = scenario["recovery_ms"] * {
                    "fadcr": 0.6, "shortest_hop": 1.8, "controlled_flooding": 0.35
                }[algorithm]
                delivered = 0
                latency_sum = 0.0
                energy_sum = 0.0
                delivered_energy = 0.0
                for trial in range(trials):
                    trial_seed = seed + scenario_index * 10_000_019 + source * 1_000_003 + trial * 9176
                    if algorithm == "controlled_flooding":
                        success, latency, energy_used, flood_path = simulate_flood(
                            source, adjacency, links, trial_seed
                        )
                        path = flood_path or path
                    elif path:
                        success, latency, energy_used = simulate_path(
                            path, links, energy, trial_seed
                        )
                    else:
                        success, latency, energy_used = False, 0.0, 0.0
                    delivered += int(success)
                    if success:
                        latency_sum += latency + recovery_ms
                        energy_sum += energy_used
                        delivered_energy += 1
                route_cost = (normalized_fadcr_cost(path, links, energy, 0.0, MAX_HOPS)
                              if algorithm == "fadcr" and path else None)
                rows.append({
                    "seed": seed, "scenario_id": scenario["id"], "scenario": scenario["name"],
                    "algorithm": algorithm, "source_id": source,
                    "logical_span_km": round(source * 0.6, 2),
                    "route": "-".join(map(str, path)),
                    "hops": len(path) - 1 if path else 0,
                    "route_cost": round(route_cost, 6) if route_cost is not None else "",
                    "trials": trials, "delivered": delivered,
                    "pdr_pct": round(100 * delivered / trials, 2),
                    "mean_latency_ms": round(latency_sum / delivered, 2) if delivered else "",
                    "energy_j_per_delivered_packet": round(energy_sum / delivered_energy, 5)
                    if delivered_energy else "",
                    "route_recovery_ms": round(recovery_ms, 2),
                })
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--trials", type=int, default=DEFAULT_TRIALS)
    parser.add_argument("--seed", type=int, default=SEED)
    parser.add_argument("--output-dir", type=Path, default=ROOT / "benchmarks")
    args = parser.parse_args()
    if args.trials < 1:
        parser.error("--trials must be positive")

    args.output_dir.mkdir(parents=True, exist_ok=True)
    rows = simulate(args.trials, args.seed)
    csv_path = args.output_dir / "fadcr_comparison.csv"
    with csv_path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)

    grouped = defaultdict(list)
    for row in rows:
        grouped[(row["scenario_id"], row["algorithm"])].append(row)
    summary = {
        "seed": args.seed,
        "trials_per_source_scenario": args.trials,
        "topology_nodes_including_gateway": 9,
        "edges": len(RAW_EDGES),
        "cost_weights": FADCR_COST_WEIGHTS,
        "scenarios": [{"id": item["id"], "name": item["name"]} for item in SCENARIOS],
        "results": [
            {
                "scenario_id": scenario_id,
                "algorithm": algorithm,
                "mean_pdr_pct": round(sum(row["pdr_pct"] for row in subset) / len(subset), 2),
                "mean_hops": round(sum(row["hops"] for row in subset) / len(subset), 2),
                "mean_latency_ms": mean_metric(subset, "mean_latency_ms"),
                "mean_energy_j_per_delivered_packet": mean_metric(
                    subset, "energy_j_per_delivered_packet", 5
                ),
                "mean_route_recovery_ms": round(
                    sum(row["route_recovery_ms"] for row in subset) / len(subset), 2
                ),
                "sources": len(subset),
            }
            for (scenario_id, algorithm), subset in sorted(grouped.items())
        ],
        "model_limitations": [
            "Synthetic static RSSI/SNR and residual-energy inputs; no field-measured propagation model.",
            "Independent seeded edge outcomes; no retransmission, interference, duty-cycle, or correlated fading model.",
            "Logical span is illustrative, not a surveyed geographic distance.",
            "Latency, energy, and route-recovery values are comparative model estimates, not measurements.",
        ],
    }
    json_path = args.output_dir / "fadcr_summary.json"
    json_path.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print(f"[SIM] Seed {args.seed}; {args.trials} trials per source/scenario; wrote {csv_path} and {json_path}")
    for item in summary["results"]:
        print(f"  {item['scenario_id']:16} {item['algorithm']:18} PDR={item['mean_pdr_pct']:.2f}% "
              f"latency={item['mean_latency_ms']:.0f}ms recovery={item['mean_route_recovery_ms']:.0f}ms")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
