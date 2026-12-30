#!/usr/bin/env python3
"""Generate publication-ready telemetry and routing figures from local CSVs."""

import argparse
import csv
import math
from collections import defaultdict
from datetime import datetime
from pathlib import Path

try:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.dates as mdates
    import matplotlib.pyplot as plt
except ImportError as exc:
    raise SystemExit("matplotlib is required; install the project's plotting dependency in its virtual environment.") from exc


ROOT = Path(__file__).resolve().parent.parent
BENCH = ROOT / "benchmarks"
FIGURES = BENCH / "figures"
FAULT_BITS = ((0x01, "Ultrasonic"), (0x02, "IMU"), (0x04, "Barometer"),
              (0x08, "GPS"), (0x10, "LoRa"))


def number(row, field):
    try:
        value = float(row[field])
        return value if math.isfinite(value) else None
    except (KeyError, TypeError, ValueError):
        return None


def read_csv(path):
    with path.open(newline="", encoding="utf-8-sig") as source:
        return list(csv.DictReader(source))


def parse_bool(value):
    return str(value).strip().lower() in ("true", "1", "yes")


def derive_pdr(rows):
    trackers = {}
    values = []
    for row in rows:
        try:
            src = int(row["src_id"])
            seq = int(row["seq"]) & 0xFFFFFFFF
        except (KeyError, TypeError, ValueError):
            values.append(None)
            continue
        state = trackers.setdefault(src, {"last": None, "received": 0, "expected": 0})
        if not parse_bool(row.get("dup", "")):
            if state["last"] is None:
                state.update({"last": seq, "expected": 1, "received": 1})
            else:
                delta = (seq - state["last"]) & 0xFFFFFFFF
                if 0 < delta < 0x80000000:
                    state["expected"] += delta
                    state["last"] = seq
                    state["received"] += 1
        values.append(100.0 * state["received"] / state["expected"] if state["expected"] else None)
    return values


def save_figure(fig, stem):
    FIGURES.mkdir(parents=True, exist_ok=True)
    for extension in ("png", "svg"):
        output = FIGURES / f"{stem}.{extension}"
        fig.savefig(output, dpi=300 if extension == "png" else None, bbox_inches="tight")
    plt.close(fig)


def plot_telemetry(path, rows):
    valid_time = []
    for row in rows:
        try:
            stamp = datetime.fromisoformat(row.get("pc_iso_time", "").replace("Z", "+00:00"))
            valid_time.append((stamp, row))
        except ValueError:
            continue
    if valid_time:
        fig, stage_ax = plt.subplots(figsize=(11, 5.2))
        rate_ax = stage_ax.twinx()
        for src in sorted({row.get("src_id", "") for _, row in valid_time}):
            series = [(stamp, row) for stamp, row in valid_time if row.get("src_id", "") == src]
            stage = [(stamp, number(row, "stage_cm")) for stamp, row in series]
            rate = [(stamp, number(row, "rate_cm_min")) for stamp, row in series]
            stage = [(t, v) for t, v in stage if v is not None]
            rate = [(t, v) for t, v in rate if v is not None]
            label = f"Buoy {int(src):02d}" if str(src).isdigit() else f"Node {src}"
            if stage:
                stage_ax.plot([p[0] for p in stage], [p[1] for p in stage],
                              marker="o", markersize=3, label=f"{label} stage")
            if rate:
                rate_ax.plot([p[0] for p in rate], [p[1] for p in rate],
                             marker=".", linestyle="--", alpha=.8, label=f"{label} rate")
        stage_ax.axhline(50, color="#e0a526", linestyle=":", label="Warning threshold (demo)")
        stage_ax.axhline(70, color="#c83b3b", linestyle=":", label="Critical threshold (demo)")
        stage_ax.set_ylabel("Stage (cm)")
        rate_ax.set_ylabel("Rate of rise (cm/min)")
        stage_ax.set_xlabel("Local receive time")
        stage_ax.xaxis.set_major_formatter(mdates.DateFormatter("%m-%d %H:%M"))
        stage_ax.grid(True, alpha=.25)
        handles, labels = stage_ax.get_legend_handles_labels()
        h2, l2 = rate_ax.get_legend_handles_labels()
        stage_ax.legend(handles + h2, labels + l2, fontsize=8, loc="best")
        fig.suptitle(f"Water stage and rate of rise · {path.name}")
        save_figure(fig, f"{path.stem}_stage_rate")

    pdr = derive_pdr(rows)
    points = []
    for row, pdr_value in zip(rows, pdr):
        x = number(row, "distance_m")
        x_label = "Measured distance (m)"
        if x is None:
            x = number(row, "hops")
            x_label = "Hop count (no measured distance in this log)"
        if x is None:
            continue
        points.append((x, number(row, "rssi_dbm"), number(row, "snr_db"),
                       number(row, "pdr_pct") if number(row, "pdr_pct") is not None else pdr_value))
    if points:
        grouped = defaultdict(list)
        for point in points:
            grouped[point[0]].append(point)
        xs = sorted(grouped)
        means = {index: [sum(p[index] for p in grouped[x] if p[index] is not None) /
                         len([p for p in grouped[x] if p[index] is not None])
                         if any(p[index] is not None for p in grouped[x]) else None
                         for x in xs] for index in (1, 2, 3)}
        fig, ax = plt.subplots(figsize=(9, 5))
        ax.plot(xs, means[1], "o-", color="#2563eb", label="Mean RSSI (dBm)")
        ax.plot(xs, means[2], "s-", color="#16a34a", label="Mean SNR (dB)")
        ax.set_xlabel(x_label)
        ax.set_ylabel("RSSI / SNR (dB)")
        ax.grid(True, alpha=.25)
        ax2 = ax.twinx()
        if any(value is not None for value in means[3]):
            ax2.plot(xs, means[3], "^-", color="#dc2626", label="PDR (%)")
            ax2.set_ylabel("Packet delivery ratio (%)")
            lines, labels = ax.get_legend_handles_labels()
            lines2, labels2 = ax2.get_legend_handles_labels()
            ax.legend(lines + lines2, labels + labels2, loc="best")
        else:
            ax.legend(loc="best")
        fig.suptitle(f"Link quality and delivery · {path.name}")
        save_figure(fig, f"{path.stem}_link_pdr")

    counts = []
    for bit, label in FAULT_BITS:
        observed = [int(number(row, "fault") or 0) for row in rows if number(row, "fault") is not None]
        counts.append(sum(bool(mask & bit) for mask in observed))
    if any(counts):
        fig, ax = plt.subplots(figsize=(8, 4.5))
        ax.bar([item[1] for item in FAULT_BITS], counts, color="#c24141")
        ax.set_ylabel("Frames with reported sensor fault")
        ax.set_title(f"Sensor fault resilience observations · {path.name}")
        ax.grid(axis="y", alpha=.25)
        save_figure(fig, f"{path.stem}_fault_resilience")
    print(f"[PLOT] {path.name}: {len(rows)} telemetry rows")


def plot_fadcr(path):
    rows = read_csv(path)
    metrics = (
        ("pdr_pct", "Packet delivery ratio (%)", "fadcr_pdr"),
        ("mean_latency_ms", "End-to-end latency (ms)", "fadcr_end_to_end_latency"),
        ("energy_j_per_delivered_packet", "Energy per delivered packet (J)", "fadcr_energy_per_delivered_packet"),
        ("route_recovery_ms", "Route recovery time (ms)", "fadcr_route_recovery_time"),
    )
    required = {"algorithm", "scenario", *(metric[0] for metric in metrics)}
    if not rows or not required.issubset(rows[0]):
        print(f"[PLOT] Skipping {path.name}: missing FADCR benchmark columns")
        return
    scenarios = list(dict.fromkeys(row["scenario"] for row in rows))
    algorithms = list(dict.fromkeys(row["algorithm"] for row in rows))
    colors = {"shortest_hop": "#2563eb", "fadcr": "#d97706",
              "controlled_flooding": "#16a34a"}
    for field, ylabel, stem in metrics:
        grouped = defaultdict(list)
        for row in rows:
            value = number(row, field)
            if value is not None:
                grouped[(row["scenario"], row["algorithm"])].append(value)
        fig, ax = plt.subplots(figsize=(10, 5.5))
        width = .8 / max(1, len(algorithms))
        xpositions = list(range(len(scenarios)))
        for index, algorithm in enumerate(algorithms):
            values = []
            for scenario in scenarios:
                sample = grouped.get((scenario, algorithm), [])
                values.append(sum(sample) / len(sample) if sample else 0)
            offset = (index - (len(algorithms) - 1) / 2) * width
            ax.bar([x + offset for x in xpositions], values, width,
                   color=colors.get(algorithm, "#64748b"),
                   label=algorithm.replace("_", " ").title())
        ax.set_xticks(xpositions)
        ax.set_xticklabels(scenarios, rotation=12, ha="right")
        ax.set_ylabel(ylabel)
        ax.grid(axis="y", alpha=.25)
        ax.legend(fontsize=9)
        fig.suptitle(f"{ylabel} · seeded synthetic Brahmaputra mesh scenarios")
        save_figure(fig, stem)
    print(f"[PLOT] {path.name}: routing comparison figure")


def main():
    global BENCH, FIGURES
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", nargs="?", type=Path, help="Optional telemetry CSV to plot instead of all telemetry logs")
    parser.add_argument("--benchmarks-dir", type=Path, default=BENCH)
    args = parser.parse_args()
    BENCH = args.benchmarks_dir
    FIGURES = BENCH / "figures"
    if args.csv:
        telemetry_paths = [args.csv]
    else:
        telemetry_paths = sorted(p for p in BENCH.glob("swarm_run_*.csv"))
    for path in telemetry_paths:
        if path.is_file():
            plot_telemetry(path, read_csv(path))
    fadcr_path = BENCH / "fadcr_comparison.csv"
    if fadcr_path.is_file():
        plot_fadcr(fadcr_path)
    if not telemetry_paths and not fadcr_path.is_file():
        parser.error(f"No telemetry or FADCR CSVs found in {BENCH}")
    print(f"[PLOT] Figures saved under {FIGURES}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
