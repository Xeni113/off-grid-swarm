import sys
from pathlib import Path
import pandas as pd
import matplotlib.pyplot as plt

bench_dir = Path(__file__).resolve().parent.parent / "benchmarks"
csv_files = sorted(bench_dir.glob("swarm_run_*.csv"), key=lambda p: p.stat().st_mtime)
if not csv_files:
    sys.exit("No swarm_run_*.csv files found in benchmarks/")

target = Path(sys.argv[1]) if len(sys.argv) > 1 else csv_files[-1]
df = pd.read_csv(target)
df["pc_iso_time"] = pd.to_datetime(df["pc_iso_time"])
unique_df = df[df["dup"] == False].copy()

fig, axes = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
fig.suptitle(f"Off-Grid Swarm Mesh Benchmark — {target.name}", fontsize=13, fontweight="bold")

for src_id, grp in unique_df.groupby("src_id"):
    lbl = f"BUOY_{int(src_id):02d}"
    axes[0].plot(grp["pc_iso_time"], grp["rssi_dbm"], marker="o", markersize=3, label=lbl)
    axes[1].plot(grp["pc_iso_time"], grp["snr_db"], marker="s", markersize=3, label=lbl)
    axes[2].plot(grp["pc_iso_time"], grp["seq"], marker="^", markersize=3, label=lbl)

axes[0].set_ylabel("RSSI (dBm)")
axes[0].grid(True, alpha=0.3)
axes[0].legend()

axes[1].set_ylabel("SNR (dB)")
axes[1].grid(True, alpha=0.3)

axes[2].set_ylabel("Packet Seq #")
axes[2].set_xlabel("Timestamp")
axes[2].grid(True, alpha=0.3)

plt.tight_layout()
out_png = target.with_suffix(".png")
plt.savefig(out_png, dpi=200)
print(f"[SAVED] {out_png} | Unique packets: {len(unique_df)} | Mean RSSI: {unique_df['rssi_dbm'].mean():.1f} dBm | Mean SNR: {unique_df['snr_db'].mean():.1f} dB")