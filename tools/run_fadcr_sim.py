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


def simulate(trials=DEFAULT_TRIALS, seed=SEED):
    links, adjacency = build_topology()
    rows = []
    for source in SOURCES:
        paths = enumerate_paths(adjacency, source)
        if not paths:
            raise RuntimeError(f"No route found from node {source} to the gateway")
        for priority in PRIORITIES:
            fadcr_path = min(
                paths,
                key=lambda path: (
                    normalized_fadcr_cost(path, links, RESIDUAL_ENERGY, priority, MAX_HOPS),
                    path,
                ),
            )
            routes = {
                "shortest_hop": shortest_hop(paths),
                "fadcr": fadcr_path,
            }
            for algorithm, path in routes.items():
                delivered = 0
                for trial in range(trials):
                    success = True
                    for left, right in zip(path, path[1:]):
                        edge_seed = seed + trial * 1_000_003 + min(left, right) * 1009 + max(left, right) * 9176
                        if random.Random(edge_seed).random() >= link_probability(links[(left, right)]):
                            success = False
                            break
                    delivered += int(success)
                rows.append({
                    "seed": seed,
                    "algorithm": algorithm,
                    "source_id": source,
                    "alert_priority": priority,
                    "logical_span_km": round(source * 0.6, 2),
                    "route": "-".join(map(str, path)),
                    "hops": len(path) - 1,
                    "route_cost": round(normalized_fadcr_cost(path, links, RESIDUAL_ENERGY,
                                                               priority, MAX_HOPS), 6),
                    "mean_relay_battery_pct": round(100 * route_energy(path), 2),
                    "trials": trials,
                    "delivered": delivered,
                    "pdr_pct": round(100 * delivered / trials, 2),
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
        grouped[(row["algorithm"], row["alert_priority"])].append(row)
    summary = {
        "seed": args.seed,
        "trials_per_source_priority": args.trials,
        "topology_nodes_including_gateway": 9,
        "edges": len(RAW_EDGES),
        "cost_weights": FADCR_COST_WEIGHTS,
        "results": [
            {
                "algorithm": algorithm,
                "alert_priority": priority,
                "mean_pdr_pct": round(sum(row["pdr_pct"] for row in subset) / len(subset), 2),
                "mean_hops": round(sum(row["hops"] for row in subset) / len(subset), 2),
                "mean_route_cost": round(sum(row["route_cost"] for row in subset) / len(subset), 4),
                "sources": len(subset),
            }
            for (algorithm, priority), subset in sorted(grouped.items())
        ],
        "model_limitations": [
            "Synthetic static RSSI/SNR and residual-energy inputs; no field-measured propagation model.",
            "Independent per-hop packet outcomes; no retries, interference, duty-cycle, or correlated fading model.",
            "Logical span is illustrative, not a surveyed geographic distance.",
        ],
    }
    json_path = args.output_dir / "fadcr_summary.json"
    json_path.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print(f"[SIM] Seed {args.seed}; {args.trials} trials per source/priority; wrote {csv_path} and {json_path}")
    for item in summary["results"]:
        print(f"  {item['algorithm']:12} priority={item['alert_priority']:.0f} "
              f"PDR={item['mean_pdr_pct']:.2f}% mean_hops={item['mean_hops']:.2f} "
              f"cost={item['mean_route_cost']:.4f}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
