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
    "pc_iso_time", "event", "pkt_type", "src_id", "dst_id", "last_hop",
    "next_hop", "hops", "seq", "dup", "rssi_dbm", "snr_db",
    "fadcr_cost", "alert", "fault", "vbat_mv", "dist_cm", "stage_cm",
    "rate_cm_min", "temp_c", "press_hpa", "tilt_deg", "motion_g",
    "gps_ok", "sats", "lat", "lon", "pdr_pct", "expected_packets",
    "lost_packets",
]
USB_IDS = {(0x10C4, 0xEA60), (0x1A86, 0x7523), (0x1A86, 0x55D4)}


def parse_gateway_json(line):
    """Decode a JSON line and normalize V3.0 gateway packet metadata."""
    packet = json.loads(line)
    if not isinstance(packet, dict):
        raise ValueError("gateway JSON line must contain an object")
    if packet.get("event") not in ("rx_telemetry", "rx_sos"):
        return None
    try:
        packet["src_id"] = int(packet["src_id"])
        packet["seq"] = int(packet["seq"]) & 0xFFFFFFFF
    except (KeyError, TypeError, ValueError) as exc:
        raise ValueError("gateway packet requires integer src_id and seq") from exc
    packet["hops"] = int(packet.get("hops", 0))
    packet["dup"] = bool(packet.get("dup", False))
    return packet


def update_pdr(stats, packet):
    """Update sequence-gap PDR for telemetry only; SOS retries are separate."""
    src = packet["src_id"]
    state = stats.setdefault(src, {"last": None, "expected": 0, "received": 0})
    if packet["event"] != "rx_telemetry":
        expected = state["expected"]
        pdr = 100.0 * state["received"] / expected if expected else 0.0
        return pdr, expected, max(0, expected - state["received"])
    seq = packet["seq"]
    if not packet["dup"]:
        if state["last"] is None:
            state.update({"last": seq, "expected": 1, "received": 1})
        else:
            delta = (seq - state["last"]) & 0xFFFFFFFF
            if 0 < delta < 0x80000000:
                state["expected"] += delta
                state["received"] += 1
                state["last"] = seq
    expected = state["expected"]
    pdr = 100.0 * state["received"] / expected if expected else 0.0
    return pdr, expected, max(0, expected - state["received"])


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
                                packet = parse_gateway_json(raw)
                            except (json.JSONDecodeError, ValueError):
                                malformed += 1
                                if malformed == 1 or malformed % 100 == 0:
                                    print(f"[LOGGER] Skipped malformed JSON line ({malformed} total).", file=sys.stderr)
                                continue
                            if packet is None:
                                print(f"[SYS] {raw}")
                                continue
                            src = packet["src_id"]
                            seq = packet["seq"]
                            hops = packet["hops"]
                            duplicate = packet["dup"]
                            pdr, expected, lost = update_pdr(stats, packet)
                            row = dict(packet)
                            row.update({
                                "pc_iso_time": datetime.now().isoformat(timespec="seconds"),
                                "pdr_pct": round(pdr, 2),
                                "expected_packets": expected,
                                "lost_packets": lost,
                            })
                            writer.writerow(row)
                            output.flush()
                            if packet["event"] == "rx_sos":
                                print(f"[SOS] BUOY_{src:02d} seq={seq} hops={hops} "
                                      f"RSSI={packet.get('rssi_dbm')}dBm")
                            elif not duplicate:
                                print(f"[{row['pc_iso_time']}] BUOY_{src:02d} seq={seq} "
                                      f"hops={hops} stage={packet.get('stage_cm')}cm "
                                      f"RSSI={packet.get('rssi_dbm')}dBm SNR={packet.get('snr_db')}dB "
                                      f"PDR={pdr:.1f}% ({expected - lost}/{expected})")
                except (serial.SerialException, OSError) as exc:
                    print(f"[LOGGER] {port} disconnected: {exc}; retrying in {args.reconnect_delay:g}s.",
                          file=sys.stderr)
                    time.sleep(max(0.1, args.reconnect_delay))
    except KeyboardInterrupt:
        print(f"\n[LOGGER] Stopped. CSV: {csv_path}")
        return 0


if __name__ == "__main__":
    raise SystemExit(main())
