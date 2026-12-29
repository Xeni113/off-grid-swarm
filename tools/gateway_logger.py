#!/usr/bin/env python3
"""Reconnectable Gateway JSON logger with sequence-gap PDR accounting."""

import argparse
import csv
import json
import sys
import time
from datetime import datetime
from pathlib import Path

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    serial = None
    list_ports = None


ROOT = Path(__file__).resolve().parent.parent
FIELDS = [
    "pc_iso_time", "src_id", "last_hop", "hops", "seq", "dup",
    "rssi_dbm", "snr_db", "alert", "fault", "vbat_mv",
    "dist_cm", "stage_cm", "rate_cm_min", "temp_c", "press_hpa",
    "tilt_deg", "motion_g", "gps_ok", "sats", "lat", "lon",
    "pdr_pct", "expected_packets", "lost_packets",
]
USB_IDS = {(0x10C4, 0xEA60), (0x1A86, 0x7523), (0x1A86, 0x55D4)}


def choose_port(requested):
    if requested:
        return requested
    if list_ports is None:
        raise RuntimeError("pyserial is unavailable; pass --port COMx after installing pyserial.")
    ports = [p for p in list_ports.comports()
             if (p.vid, p.pid) in USB_IDS or any(n in (p.description or "").lower()
                                                for n in ("cp210", "ch340", "ch910"))]
    if len(ports) != 1:
        found = ", ".join(p.device for p in ports) or "none"
        raise RuntimeError(f"Expected one ESP32 serial adapter, found {found}; specify --port COMx.")
    return ports[0].device


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="Gateway serial port (auto-detect one supported adapter if omitted)")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--reconnect-delay", type=float, default=2.0)
    args = parser.parse_args()
    if serial is None:
        parser.error("pyserial is required; install it in the project virtual environment.")
    try:
        port = choose_port(args.port)
    except RuntimeError as exc:
        parser.error(str(exc))

    ROOT.joinpath("benchmarks").mkdir(exist_ok=True)
    csv_path = ROOT / "benchmarks" / f"swarm_run_{datetime.now():%Y%m%d_%H%M%S}.csv"
    stats = {}
    malformed = 0
    print(f"[LOGGER] {port} @ {args.baud}; recording {csv_path}")

    try:
        with csv_path.open("w", newline="", encoding="utf-8") as output:
            writer = csv.DictWriter(output, fieldnames=FIELDS, extrasaction="ignore")
            writer.writeheader()
            output.flush()
            while True:
                try:
                    with serial.Serial(port, args.baud, timeout=1) as device:
                        print(f"[LOGGER] Connected to {port}")
                        while True:
                            raw = device.readline().decode("utf-8", errors="replace").strip()
                            if not raw:
                                continue
                            try:
                                packet = json.loads(raw)
                            except json.JSONDecodeError:
                                malformed += 1
                                if malformed == 1 or malformed % 100 == 0:
                                    print(f"[LOGGER] Skipped malformed JSON line ({malformed} total).", file=sys.stderr)
                                continue
                            if not isinstance(packet, dict):
                                malformed += 1
                                continue
                            if packet.get("event") != "rx_telemetry":
                                print(f"[SYS] {packet}")
                                continue
                            try:
                                src = int(packet["src_id"])
                                seq = int(packet["seq"]) & 0xFFFFFFFF
                                hops = int(packet.get("hops", 0))
                            except (KeyError, TypeError, ValueError):
                                malformed += 1
                                continue

                            state = stats.setdefault(src, {"last": None, "expected": 0, "received": 0,
                                                           "duplicates": 0, "relayed": 0})
                            duplicate = bool(packet.get("dup", False))
                            if duplicate:
                                state["duplicates"] += 1
                            else:
                                if state["last"] is None:
                                    state["last"] = seq
                                    state["expected"] = 1
                                    state["received"] = 1
                                    state["relayed"] += int(hops > 0)
                                else:
                                    delta = (seq - state["last"]) & 0xFFFFFFFF
                                    if 0 < delta < 0x80000000:
                                        state["expected"] += delta
                                        state["last"] = seq
                                        state["received"] += 1
                                        state["relayed"] += int(hops > 0)
                                    elif delta == 0:
                                        state["duplicates"] += 1
                                # Equal or older out-of-order frames do not inflate PDR.
                            expected = state["expected"]
                            pdr = 100.0 * state["received"] / expected if expected else 0.0
                            row = dict(packet)
                            row.update({
                                "pc_iso_time": datetime.now().isoformat(timespec="seconds"),
                                "src_id": src, "seq": seq, "hops": hops, "dup": duplicate,
                                "pdr_pct": round(pdr, 2),
                                "expected_packets": expected,
                                "lost_packets": max(0, expected - state["received"]),
                            })
                            writer.writerow(row)
                            output.flush()
                            if not duplicate:
                                print(f"[{row['pc_iso_time']}] BUOY_{src:02d} seq={seq} "
                                      f"hops={hops} stage={packet.get('stage_cm')}cm "
                                      f"RSSI={packet.get('rssi_dbm')}dBm SNR={packet.get('snr_db')}dB "
                                      f"PDR={pdr:.1f}% ({state['received']}/{expected})")
                except (serial.SerialException, OSError) as exc:
                    print(f"[LOGGER] {port} disconnected: {exc}; retrying in {args.reconnect_delay:g}s.",
                          file=sys.stderr)
                    time.sleep(max(0.1, args.reconnect_delay))
    except KeyboardInterrupt:
        print(f"\n[LOGGER] Stopped. CSV: {csv_path}")
        return 0


if __name__ == "__main__":
    raise SystemExit(main())
