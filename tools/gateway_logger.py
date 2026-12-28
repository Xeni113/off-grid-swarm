import csv
import json
import sys
from collections import defaultdict
from datetime import datetime
from pathlib import Path
import serial

PORT = sys.argv[1] if len(sys.argv) > 1 else "COM6"
BAUD = 115200

out_dir = Path(__file__).resolve().parent.parent / "benchmarks"
out_dir.mkdir(exist_ok=True)
csv_path = out_dir / f"swarm_run_{datetime.now():%Y%m%d_%H%M%S}.csv"

FIELDS = [
    "pc_iso_time", "src_id", "last_hop", "hops", "seq", "dup",
    "rssi_dbm", "snr_db", "alert", "fault", "vbat_mv",
    "dist_cm", "stage_cm", "rate_cm_min", "temp_c", "press_hpa",
    "tilt_deg", "motion_g", "gps_ok", "sats", "lat", "lon"
]

node_stats = defaultdict(lambda: {"first_seq": None, "last_seq": None, "unique_rx": 0, "dups": 0, "relayed": 0})

print(f"[LOGGER] Listening on {PORT} @ {BAUD} -> {csv_path}")
with serial.Serial(PORT, BAUD, timeout=1) as ser, open(csv_path, "w", newline="") as f:
    writer = csv.DictWriter(f, fieldnames=FIELDS, extrasaction="ignore")
    writer.writeheader()

    while True:
        raw = ser.readline().decode("utf-8", errors="replace").strip()
        if not raw or not raw.startswith("{"):
            continue
        try:
            pkt = json.loads(raw)
        except json.JSONDecodeError:
            continue

        if pkt.get("event") != "rx_telemetry":
            print(f"[SYS] {pkt}")
            continue

        pkt["pc_iso_time"] = datetime.now().isoformat(timespec="seconds")
        writer.writerow(pkt)
        f.flush()

        src = pkt["src_id"]
        seq = pkt["seq"]
        st = node_stats[src]

        if pkt["dup"]:
            st["dups"] += 1
            continue

        st["unique_rx"] += 1
        if pkt["hops"] > 0:
            st["relayed"] += 1
        if st["first_seq"] is None or seq < st["first_seq"]:
            st["first_seq"] = seq
        if st["last_seq"] is None or seq > st["last_seq"]:
            st["last_seq"] = seq

        expected = (st["last_seq"] - st["first_seq"]) + 1
        pdr = (st["unique_rx"] / expected) * 100.0 if expected > 0 else 100.0

        print(
            f"[{pkt['pc_iso_time']}] BUOY_{src:02d} seq={seq} hops={pkt['hops']} "
            f"stage={pkt['stage_cm']}cm RSSI={pkt['rssi_dbm']}dBm SNR={pkt['snr_db']}dB "
            f"| PDR={pdr:.1f}% ({st['unique_rx']}/{expected}, relayed={st['relayed']}, dups={st['dups']})"
        )