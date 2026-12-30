#!/usr/bin/env python3
"""Offline-first local dashboard for Gateway telemetry or simulated demo data."""

import argparse
import csv
import html
import json
import math
import threading
import time
from collections import deque
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    serial = None
    list_ports = None


ROOT = Path(__file__).resolve().parent.parent
BENCHMARKS_DIR = ROOT / "benchmarks"
FAULTS = ((0x01, "US"), (0x02, "IMU"), (0x04, "BARO"),
          (0x08, "GPS"), (0x10, "LORA"), (0x20, "BAT"))
USB_IDS = {(0x10C4, 0xEA60), (0x1A86, 0x7523), (0x1A86, 0x55D4)}
LOCK = threading.Lock()
HISTORY = deque(maxlen=240)
NODES = {}
STATE = {"source": "Waiting for serial or demo", "connected": False, "demo": False,
         "malformed": 0}
SEQUENCES = {}
SOS = {"active": False, "acknowledged": False, "packet": None}
REPLAY_LOCK = threading.RLock()
REPLAY = {"active": False, "file": None, "packets": [], "index": -1,
          "playing": False, "speed": 1, "next_tick": 0.0}
SCENARIO_LOCK = threading.Lock()
SCENARIO = {"active": False, "complete": False, "started_at": None,
            "next_sample": 0, "sample_index": 0, "emitted": set()}


def detect_port(requested):
    if requested or list_ports is None:
        return requested
    ports = [p for p in list_ports.comports()
             if (p.vid, p.pid) in USB_IDS or any(n in (p.description or "").lower()
                                                for n in ("cp210", "ch340", "ch910"))]
    return ports[0].device if len(ports) == 1 else None


def add_packet(packet):
    if packet.get("event") not in ("rx_telemetry", "rx_sos", "rx_ack"):
        return
    try:
        src = int(packet["src_id"])
        seq = int(packet["seq"]) & 0xFFFFFFFF
        fault = int(packet.get("fault", 0))
    except (KeyError, TypeError, ValueError):
        return
    now = datetime.now().isoformat(timespec="seconds")
    packet = dict(packet)
    packet.update({"src_id": src, "seq": seq, "fault": fault,
                   "pc_iso_time": packet.get("pc_iso_time", now)})
    with LOCK:
        state = SEQUENCES.setdefault(src, {"last": None, "received": 0, "expected": 0})
        if packet["event"] == "rx_telemetry" and not packet.get("dup", False):
            if state["last"] is None:
                state.update({"last": seq, "expected": 1, "received": 1})
            else:
                delta = (seq - state["last"]) & 0xFFFFFFFF
                if 0 < delta < 0x80000000:
                    state["expected"] += delta
                    state["received"] += 1
                    state["last"] = seq
        recorded_pdr = packet.pop("_recorded_pdr_pct", None)
        packet["pdr_pct"] = (
            round(recorded_pdr, 1) if recorded_pdr is not None else
            round(100.0 * state["received"] / state["expected"], 1) if state["expected"] else 0
        )
        packet["expected_packets"] = state["expected"]
        packet["lost_packets"] = max(0, state["expected"] - state["received"])
        packet["sensor_health"] = {name: not bool(fault & bit) for bit, name in FAULTS}
        HISTORY.append(packet)
        if packet["event"] == "rx_sos":
            SOS.update({"active": True, "acknowledged": False, "packet": packet})
        elif packet["event"] == "rx_ack":
            if SOS["active"] and packet.get("dst_id") == SOS["packet"]["src_id"] \
                    and packet["seq"] == SOS["packet"]["seq"]:
                SOS["acknowledged"] = True
        elif packet["event"] == "rx_telemetry":
            NODES[str(src)] = packet


def demo_packet(index):
    t = index / 8.0
    stage = round(39 + 34 * (0.5 + 0.5 * math.sin(t / 8)), 1)
    alert = "CRITICAL" if stage >= 70 else "WARNING" if stage >= 50 else "NORMAL"
    src = (1, 2, 201)[index % 3]
    next_hop = {1: 201, 2: 201, 201: 0}[src]
    return {
        "event": "rx_telemetry", "pkt_type": 1, "gateway_id": 0, "src_id": src,
        "last_hop": src, "next_hop": next_hop, "hops": index % 3, "ttl": 3,
        "seq": index // 3, "rssi_dbm": -63 - (index % 25), "snr_db": 8.5 - (index % 5),
        "fadcr_cost": round(0.12 + (index % 8) / 100, 3),
        "alert": alert, "fault": 0x08 if index % 19 == 0 else 0,
        "vbat_mv": 3850, "dist_cm": round(100 - stage, 1),
        "stage_cm": stage, "rate_cm_min": round(0.7 * math.cos(t / 8), 2),
        "temp_c": 24.7, "press_hpa": 1007.2, "tilt_deg": 2.8,
        "motion_g": 0.04, "gps_ok": index % 19 != 0,
        "sats": 7, "lat": 26.1445, "lon": 91.7362,
    }


def demo_sos_packet(index):
    packet = demo_packet(index)
    packet.update({"event": "rx_sos", "pkt_type": 2, "src_id": 1,
                   "seq": index // 60, "alert": "SOS_EMERGENCY"})
    return packet


def _clear_stream_state():
    with LOCK:
        HISTORY.clear()
        NODES.clear()
        SEQUENCES.clear()
        SOS.update({"active": False, "acknowledged": False, "packet": None})


def _number(row, key, integer=False):
    value = row.get(key)
    if value is None or not str(value).strip():
        return None
    try:
        number = int(value) if integer else float(value)
        if not integer and not math.isfinite(number):
            return None
        return number
    except (TypeError, ValueError):
        return None


def _bool(value):
    return str(value).strip().lower() in ("1", "true", "yes", "on")


def load_replay_packets(filename):
    if not filename or Path(filename).name != filename or not filename.lower().endswith(".csv"):
        raise ValueError("Choose a CSV file from the benchmarks directory.")
    base = BENCHMARKS_DIR.resolve()
    path = (base / filename).resolve()
    if path.parent != base or not path.is_file():
        raise ValueError("The selected benchmark CSV does not exist.")

    integer_fields = ("pkt_type", "src_id", "dst_id", "last_hop", "next_hop",
                      "hops", "seq", "fault", "vbat_mv", "sats",
                      "expected_packets", "lost_packets")
    number_fields = ("rssi_dbm", "snr_db", "fadcr_cost", "dist_cm",
                     "stage_cm", "rate_cm_min", "temp_c", "press_hpa",
                     "tilt_deg", "motion_g", "lat", "lon", "pdr_pct")
    packets = []
    generated_sequences = {}
    with path.open(newline="", encoding="utf-8-sig") as source:
        for row in csv.DictReader(source):
            event = (row.get("event") or "").strip().lower()
            pkt_type = _number(row, "pkt_type", integer=True)
            if not event:
                event = "rx_sos" if pkt_type == 2 else "rx_ack" if pkt_type == 3 else "rx_telemetry"
            if event not in ("rx_telemetry", "rx_sos", "rx_ack"):
                continue
            src = _number(row, "src_id", integer=True)
            if src is None:
                src = _number(row, "source_id", integer=True)
            if src is None:
                src = _number(row, "node_id", integer=True)
            if src is None:
                src = 1
            seq = _number(row, "seq", integer=True)
            if seq is None:
                seq = generated_sequences.get(src, 0)
            generated_sequences[src] = seq + 1
            packet = {key: value for key in integer_fields
                      if (value := _number(row, key, integer=True)) is not None}
            packet.update({key: value for key in number_fields
                           if (value := _number(row, key)) is not None})
            if "pdr_pct" in packet:
                packet["_recorded_pdr_pct"] = packet["pdr_pct"]
            if "fadcr_cost" not in packet:
                route_cost = _number(row, "route_cost")
                if route_cost is not None:
                    packet["fadcr_cost"] = route_cost
            for key in ("scenario", "scenario_id", "algorithm", "route",
                        "logical_span_km", "mean_latency_ms",
                        "energy_j_per_delivered_packet"):
                value = row.get(key)
                if value is not None and value != "":
                    packet[key] = value
            packet.update({
                "event": event, "src_id": src, "seq": seq & 0xFFFFFFFF,
                "pc_iso_time": row.get("pc_iso_time") or row.get("timestamp") or "",
                "alert": row.get("alert") or "",
                "dup": _bool(row.get("dup", "")),
                "gps_ok": _bool(row.get("gps_ok", "")),
            })
            packets.append(packet)
    if not packets:
        raise ValueError("The selected CSV contains no valid gateway packet rows.")
    return packets


def replay_status():
    with REPLAY_LOCK:
        return {
            "files": sorted(path.name for path in BENCHMARKS_DIR.glob("*.csv") if path.is_file()),
            "active": REPLAY["active"], "file": REPLAY["file"],
            "index": REPLAY["index"], "count": len(REPLAY["packets"]),
            "playing": REPLAY["playing"], "speed": REPLAY["speed"],
        }


def _apply_replay_packet(packet):
    add_packet(packet)


def start_replay(filename):
    packets = load_replay_packets(filename)
    with SCENARIO_LOCK:
        SCENARIO.update({"active": False, "complete": False, "started_at": None})
    with REPLAY_LOCK:
        REPLAY.update({"active": True, "file": filename, "packets": packets,
                       "index": 0, "playing": False, "speed": 1, "next_tick": 0.0})
        with LOCK:
            STATE.update({"demo": False, "source": f"CSV replay · {filename}", "connected": True})
        _clear_stream_state()
        _apply_replay_packet(packets[0])


def _rebuild_replay(index):
    with REPLAY_LOCK:
        packets = REPLAY["packets"]
        index = max(0, min(index, len(packets) - 1))
        REPLAY["index"] = index
        REPLAY["next_tick"] = time.monotonic() + 1.0 / REPLAY["speed"]
        selected = packets[:index + 1]
        _clear_stream_state()
        for packet in selected:
            _apply_replay_packet(packet)


def control_replay(payload):
    action = payload.get("action")
    if action == "load":
        start_replay(payload.get("file", ""))
    elif action == "play" or action == "pause":
        with REPLAY_LOCK:
            if not REPLAY["active"]:
                raise ValueError("Load a benchmark CSV before playback.")
            REPLAY["playing"] = action == "play"
            REPLAY["next_tick"] = time.monotonic() + 1.0 / REPLAY["speed"]
    elif action == "speed":
        try:
            speed = int(payload.get("speed"))
        except (TypeError, ValueError) as exc:
            raise ValueError("Playback speed must be 1x, 5x, or 20x.") from exc
        if speed not in (1, 5, 20):
            raise ValueError("Playback speed must be 1x, 5x, or 20x.")
        with REPLAY_LOCK:
            REPLAY["speed"] = speed
            REPLAY["next_tick"] = time.monotonic() + 1.0 / speed
    elif action == "seek":
        try:
            index = int(payload.get("index"))
        except (TypeError, ValueError) as exc:
            raise ValueError("Replay position must be an integer.") from exc
        with REPLAY_LOCK:
            if not REPLAY["active"]:
                raise ValueError("Load a benchmark CSV before seeking.")
        _rebuild_replay(index)
    else:
        raise ValueError("Unknown replay action.")
    status = replay_status()
    with LOCK:
        STATE["source"] = f"CSV replay · {status['file']}"
        STATE["connected"] = True
    return replay_status()


def service_replay(now=None):
    with REPLAY_LOCK:
        if not REPLAY["active"]:
            return False
        if not REPLAY["playing"]:
            return True
        now = time.monotonic() if now is None else now
        packets = REPLAY["packets"]
        due = []
        while now >= REPLAY["next_tick"] and REPLAY["index"] < len(packets) - 1:
            REPLAY["index"] += 1
            due.append(packets[REPLAY["index"]])
            REPLAY["next_tick"] += 1.0 / REPLAY["speed"]
        if REPLAY["index"] >= len(packets) - 1:
            REPLAY["playing"] = False
        for packet in due:
            _apply_replay_packet(packet)
    return True


def scenario_status():
    with SCENARIO_LOCK:
        started = SCENARIO["started_at"]
        elapsed = max(0.0, time.monotonic() - started) if started is not None else 0.0
        return {"active": SCENARIO["active"], "complete": SCENARIO["complete"],
                "elapsed_seconds": min(60, int(elapsed))}


def start_scenario():
    with REPLAY_LOCK:
        REPLAY["active"] = False
        REPLAY["playing"] = False
    with SCENARIO_LOCK:
        SCENARIO.update({"active": True, "complete": False,
                         "started_at": time.monotonic(), "next_sample": 0,
                         "sample_index": 0, "emitted": set()})
        with LOCK:
            STATE.update({"demo": False, "source": "Brahmaputra Flood + SOS Demo", "connected": True})
        _clear_stream_state()
    service_scenario()
    return scenario_status()


def _scenario_telemetry(elapsed, sequence):
    if elapsed <= 20:
        stage = 35.0 + 19.0 * elapsed / 20.0
        rate = 57.0
    elif elapsed <= 40:
        stage = 54.0 + 20.0 * (elapsed - 20.0) / 20.0
        rate = 60.0
    else:
        stage = 74.0
        rate = 0.0
    alert = "CRITICAL" if stage >= 70 else "WARNING" if stage >= 50 else "NORMAL"
    drifting = elapsed >= 15
    return {
        "event": "rx_telemetry", "pkt_type": 1, "gateway_id": 0, "src_id": 1,
        "dst_id": 0, "last_hop": 201 if drifting else 1,
        "next_hop": 201 if drifting else 0, "hops": 1 if drifting else 0,
        "ttl": 3, "seq": sequence, "rssi_dbm": -96 if drifting else -65,
        "snr_db": -1.5 if drifting else 9.0,
        "fadcr_cost": 0.46 if drifting else 0.12, "alert": alert, "fault": 0,
        "vbat_mv": 3820, "dist_cm": round(100.0 - stage, 1),
        "stage_cm": round(stage, 1), "rate_cm_min": rate,
        "temp_c": 25.8, "press_hpa": 1006.4, "tilt_deg": 8.2 if drifting else 2.1,
        "motion_g": 0.42 if drifting else 0.04, "gps_ok": True, "sats": 8,
        "lat": 26.185 + sequence * 0.000001, "lon": 91.746 + sequence * 0.000001,
    }


def service_scenario(now=None):
    now = time.monotonic() if now is None else now
    with SCENARIO_LOCK:
        if not SCENARIO["active"]:
            return SCENARIO["complete"]
        elapsed = max(0.0, now - SCENARIO["started_at"])
        packets = []
        if elapsed >= SCENARIO["next_sample"]:
            sample_elapsed = SCENARIO["next_sample"]
            sequence = SCENARIO["sample_index"]
            packets.append(_scenario_telemetry(sample_elapsed, sequence))
            SCENARIO["sample_index"] += 1
            SCENARIO["next_sample"] += 5
            if sample_elapsed % 10 == 0:
                packets.append({
                    "event": "rx_telemetry", "pkt_type": 1, "src_id": 201,
                    "last_hop": 201, "next_hop": 0, "hops": 0,
                    "seq": sample_elapsed // 10, "rssi_dbm": -68, "snr_db": 8.0,
                    "fadcr_cost": 0.1, "alert": "NORMAL", "fault": 0,
                    "vbat_mv": 3980, "stage_cm": None, "rate_cm_min": None,
                    "gps_ok": False, "lat": None, "lon": None,
                })
        sos_seq = 1001
        for trigger, key, packet in (
            (42, "sos_origin", {"event": "rx_sos", "pkt_type": 2, "src_id": 1,
                                "dst_id": 0, "last_hop": 1, "next_hop": 201,
                                "hops": 0, "seq": sos_seq, "alert": "SOS_EMERGENCY",
                                "rssi_dbm": -96, "snr_db": -1.5, "fadcr_cost": 0.46,
                                "fault": 0, "vbat_mv": 3820, "lat": 26.185, "lon": 91.746}),
            (46, "sos_relay", {"event": "rx_sos", "pkt_type": 2, "src_id": 1,
                               "dst_id": 0, "last_hop": 201, "next_hop": 0,
                               "hops": 1, "seq": sos_seq, "alert": "SOS_EMERGENCY",
                               "rssi_dbm": -68, "snr_db": 8.0, "fadcr_cost": 0.1,
                               "fault": 0, "vbat_mv": 3980, "lat": 26.185, "lon": 91.746}),
            (50, "gateway_ack", {"event": "rx_ack", "pkt_type": 3, "src_id": 0,
                                 "dst_id": 1, "last_hop": 0, "next_hop": 201,
                                 "hops": 0, "seq": sos_seq, "alert": "ACK"}),
        ):
            if elapsed >= trigger and key not in SCENARIO["emitted"]:
                SCENARIO["emitted"].add(key)
                packets.append(packet)
        if elapsed >= 60:
            SCENARIO["active"] = False
            SCENARIO["complete"] = True
            with LOCK:
                STATE["source"] = "Brahmaputra Flood + SOS Demo complete"
                STATE["connected"] = True
        complete = SCENARIO["complete"]
    for packet in packets:
        add_packet(packet)
    return True if complete or packets or scenario_status()["active"] else False


def telemetry_worker(port):
    serial_port = None
    next_demo = 0.0
    demo_index = 0
    while True:
        if service_scenario():
            if serial_port is not None:
                serial_port.close()
                serial_port = None
            time.sleep(0.1)
            continue
        if service_replay():
            if serial_port is not None:
                serial_port.close()
                serial_port = None
            time.sleep(0.1)
            continue
        with LOCK:
            demo_mode = STATE["demo"]
        if demo_mode:
            if serial_port is not None:
                serial_port.close()
                serial_port = None
            if time.monotonic() >= next_demo:
                if demo_index % 90 == 30:
                    add_packet(demo_sos_packet(demo_index))
                else:
                    add_packet(demo_packet(demo_index))
                demo_index += 1
                next_demo = time.monotonic() + 1.0
            with LOCK:
                STATE.update({"source": "Built-in simulated telemetry", "connected": True})
            time.sleep(0.1)
            continue

        if serial is None:
            with LOCK:
                STATE.update({"source": "pyserial unavailable; demo mode is available", "connected": False})
            time.sleep(1)
            continue

        try:
            if serial_port is None or not serial_port.is_open:
                active_port = detect_port(port)
                if not active_port:
                    with LOCK:
                        STATE.update({"source": "No supported ESP32 serial port detected", "connected": False})
                    time.sleep(1)
                    continue
                serial_port = serial.Serial(active_port, 115200, timeout=1)
                with LOCK:
                    STATE.update({"source": f"Gateway serial {active_port}", "connected": True})
            raw = serial_port.readline().decode("utf-8", errors="replace").strip()
            if raw:
                try:
                    packet = json.loads(raw, parse_constant=lambda _value: None)
                except json.JSONDecodeError:
                    with LOCK:
                        STATE["malformed"] += 1
                    continue
                if isinstance(packet, dict):
                    add_packet(packet)
        except (serial.SerialException, OSError):
            if serial_port is not None:
                serial_port.close()
                serial_port = None
            with LOCK:
                STATE.update({"source": "Gateway disconnected; reconnecting", "connected": False})
            time.sleep(2)


HTML = r"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Off-Grid Swarm | Rescue Operations & Mesh Console</title>
<style>
:root{color-scheme:dark;font:15px system-ui;background:#09111b;color:#e5edf5}
*{box-sizing:border-box}body{margin:0 auto;padding:22px;max-width:1500px}
header{display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap}
h1{font-size:1.35rem;margin:0}.muted,small{color:#9ba9b9}
button{background:#1d4ed8;color:#fff;border:0;border-radius:7px;padding:10px 14px;cursor:pointer}
button.secondary{background:#304154}.toolbar{display:flex;gap:8px;flex-wrap:wrap}
.replay-controls{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin-top:14px}
.replay-controls select,.replay-controls input{background:#172536;color:#e5edf5;border:1px solid #40536a;border-radius:6px;padding:7px}
.replay-controls input[type=range]{flex:1;min-width:180px}
.panel,.card{background:#111c29;border:1px solid #28384a;border-radius:12px;padding:16px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(270px,1fr));gap:14px;margin:16px 0}
.columns{display:grid;grid-template-columns:1fr 1fr;gap:14px}.stage{font-size:1.8rem;font-weight:700;margin:8px 0}
.NORMAL{color:#34d399}.WARNING{color:#fbbf24}.CRITICAL,.SOS_EMERGENCY{color:#fb7185}.SENSOR_ERROR{color:#cbd5e1}
.badges{display:flex;flex-wrap:wrap;gap:6px;margin-top:12px}.badge{background:#263548;border-radius:12px;padding:4px 8px;font-size:.8rem}
.ok{color:#6ee7b7}.fail{color:#fca5a5}
.alert{display:none;border:2px solid #fb7185;background:#3b101b;padding:14px 18px;border-radius:12px;margin:16px 0}
.alert.active{display:flex;justify-content:space-between;align-items:center;gap:12px;animation:pulse 1.3s infinite}
.alert.acked{border-color:#34d399;background:#102d27;animation:none}
@keyframes pulse{50%{box-shadow:0 0 20px #fb718577}}
svg{width:100%;height:auto;min-height:220px;background:#0b1520;border-radius:8px}
.link{stroke:#4b647b;stroke-width:2}.link.active{stroke:#34d399;stroke-width:4}
.node circle{fill:#1d4ed8;stroke:#bfdbfe;stroke-width:2}.node.gateway circle{fill:#d97706}.node.anchor circle{fill:#059669}
.node text{fill:#e5edf5;font-size:13px;text-anchor:middle}.edge-label{fill:#a9bfd4;font-size:11px;text-anchor:middle}
.chart{height:100px}table{width:100%;border-collapse:collapse;background:#111c29}
td,th{text-align:left;padding:8px;border-bottom:1px solid #263548}.scroll{overflow:auto}
footer{margin-top:16px;color:#93a4b7}@media(max-width:800px){.columns{grid-template-columns:1fr}body{padding:14px}}
</style></head>
<body><header><div><h1>OFF-GRID SWARM · RESCUE OPERATIONS & MESH CONSOLE</h1>
<small id="status">Connecting…</small></div><div class="toolbar">
<button id="demo" type="button">Enable multi-node demo</button>
<button id="scenario" type="button">Run Flood + SOS Demo</button>
<button id="audio" class="secondary" type="button">Enable SOS audio</button></div></header>
<section class="panel replay-controls" aria-label="Recorded CSV replay">
<label for="replayFile">Recorded CSV</label><select id="replayFile"><option value="">Select benchmark CSV…</option></select>
<button id="replayLoad" class="secondary" type="button">Load</button>
<button id="replayPlay" class="secondary" type="button">Play</button>
<label for="replaySpeed">Speed</label><select id="replaySpeed">
<option value="1">1x</option><option value="5">5x</option><option value="20">20x</option></select>
<input id="replaySeek" type="range" min="0" max="0" value="0" aria-label="Replay position">
<span id="replayPosition" class="muted">No replay loaded</span>
<button id="export" class="secondary" type="button">Export Snapshot Report</button></section>
<section id="sos" class="alert" role="alert" aria-live="assertive"><strong id="sosText">SOS EMERGENCY</strong>
<button id="ack" type="button">Acknowledge SOS</button></section>
<section class="grid" id="cards" aria-live="polite"></section>
<div class="columns"><section class="panel"><h2>Live FADCR mesh topology</h2>
<svg id="topology" viewBox="0 0 760 270" role="img" aria-label="Interactive mesh topology"></svg>
<small>Link labels show RSSI/SNR; node labels show next hop and FADCR cost.</small></section>
<section class="panel"><h2>Stage / rate-of-rise trend</h2><div id="trends"></div>
<h2>Offline coordinate plot</h2><svg id="map" viewBox="0 0 500 220" role="img" aria-label="Offline GPS coordinate plot"></svg></section></div>
<h2>Recent gateway packets</h2><div class="scroll"><table><thead><tr><th>Time</th><th>Event</th><th>Node</th>
<th>Seq</th><th>Stage</th><th>Rise rate</th><th>Next hop</th><th>Hops</th><th>RSSI/SNR</th>
<th>FADCR</th><th>PDR</th></tr></thead><tbody id="rows"></tbody></table></div>
<footer>Fully local assets and rendering; demo values are synthetic. This prototype is not a certified flood-warning service.</footer>
<script>
const esc=v=>v==null?"—":String(v),labels={"0":"GATEWAY_01","1":"BUOY_01","2":"BUOY_02","201":"ANCHOR_01"};
const positions={"1":[90,60],"2":[90,205],"201":[380,135],"0":[670,135]};
let audioEnabled=false,lastSosKey="";
function svgNode(name,attrs={},text=""){const e=document.createElementNS("http://www.w3.org/2000/svg",name);for(const [k,v] of Object.entries(attrs))e.setAttribute(k,v);if(text)e.textContent=text;return e}
function renderTopology(nodes){
 const svg=document.getElementById("topology");svg.replaceChildren();const links=new Map();
 for(const n of Object.values(nodes)){const id=String(n.src_id),to=String(n.next_hop),from=String(n.last_hop);
  if(positions[id]&&positions[to]&&to!=="255"&&id!==to)links.set(`${id}-${to}`,{from:id,to,n});
  if(positions[from]&&positions[id]&&from!==id)links.set(`rx-${from}-${id}`,{from,to:id,n,rx:true});
 }
 for(const link of links.values()){const [x1,y1]=positions[link.from],[x2,y2]=positions[link.to],n=link.n;
  const line=svgNode("line",{x1,y1,x2,y2,class:"link active",tabindex:"0"});
  line.appendChild(svgNode("title",{},`${labels[link.from]} → ${labels[link.to]} · RSSI ${n.rssi_dbm} dBm · SNR ${n.snr_db} dB · FADCR ${n.fadcr_cost}`));
  svg.appendChild(line);
  svg.appendChild(svgNode("text",{x:(x1+x2)/2,y:(y1+y2)/2-7,class:"edge-label"},
   `${esc(n.rssi_dbm)}dBm / ${esc(n.snr_db)}dB${link.rx?" · RX":""}`));
 }
 for(const id of ["1","2","201","0"]){const [x,y]=positions[id],n=nodes[id],g=svgNode("g",{class:`node ${id==="0"?"gateway":id==="201"?"anchor":""}`});
  g.setAttribute("tabindex","0");
  g.appendChild(svgNode("circle",{cx:x,cy:y,r:23}));g.appendChild(svgNode("text",{x,y:y+4},labels[id]));
  if(n)g.appendChild(svgNode("text",{x,y:y+43},`NH ${esc(n.next_hop)} · C ${esc(n.fadcr_cost)}`));svg.appendChild(g);
 }
}
function renderMap(history){
 const svg=document.getElementById("map");svg.replaceChildren();
 svg.appendChild(svgNode("rect",{x:26,y:15,width:448,height:180,fill:"#0b1520",stroke:"#304154"}));
 const points=history.filter(n=>n.gps_ok&&Number.isFinite(+n.lat)&&Number.isFinite(+n.lon)).slice(-40);
 if(!points.length){svg.appendChild(svgNode("text",{x:250,y:112,fill:"#9ba9b9","text-anchor":"middle"},"Waiting for GPS fixes"));return}
 const lats=points.map(p=>+p.lat),lons=points.map(p=>+p.lon),minLat=Math.min(...lats),maxLat=Math.max(...lats),minLon=Math.min(...lons),maxLon=Math.max(...lons);
 points.forEach(p=>{const x=38+(+p.lon-minLon)/(maxLon-minLon||1)*424,y=185-(+p.lat-minLat)/(maxLat-minLat||1)*160;
  const circle=svgNode("circle",{cx:x,cy:y,r:5,fill:p.src_id===201?"#34d399":p.src_id===2?"#fbbf24":"#60a5fa"});
  circle.appendChild(svgNode("title",{},`${labels[String(p.src_id)]||p.src_id}: ${p.lat}, ${p.lon}`));svg.appendChild(circle);
 });
 svg.appendChild(svgNode("text",{x:28,y:213,fill:"#9ba9b9","font-size":"11"},`lat ${minLat.toFixed(5)}–${maxLat.toFixed(5)} · lon ${minLon.toFixed(5)}–${maxLon.toFixed(5)}`));
}
function renderTrends(history){
 const box=document.getElementById("trends"),recent=history.filter(n=>n.event==="rx_telemetry"&&n.stage_cm!=null).slice(-36);
 if(!recent.length){box.textContent="Waiting for stage telemetry";return}
 const values=recent.map(n=>+n.stage_cm),rates=recent.map(n=>n.rate_cm_min==null?null:+n.rate_cm_min);
 const lo=Math.min(...values),hi=Math.max(...values),validRates=rates.filter(v=>v!==null&&Number.isFinite(v));
 const points=series=>{
  const available=series.filter(v=>v!==null&&Number.isFinite(v));if(!available.length)return "";
  const min=Math.min(...available),max=Math.max(...available);
  return series.map((v,i)=>v===null||!Number.isFinite(v)?null:
   `${10+i*480/Math.max(1,series.length-1)},${90-(v-min)/(max-min||1)*75}`).filter(Boolean).join(" ");
 };
 const svg=svgNode("svg",{viewBox:"0 0 500 105",class:"chart"});
 svg.appendChild(svgNode("polyline",{points:points(values),fill:"none",stroke:"#38bdf8","stroke-width":"3"}));
 if(validRates.length)svg.appendChild(svgNode("polyline",{points:points(rates),fill:"none",stroke:"#fb923c","stroke-width":"2"}));
 svg.appendChild(svgNode("text",{x:12,y:13,fill:"#38bdf8","font-size":"11"},"stage cm"));
 svg.appendChild(svgNode("text",{x:80,y:13,fill:"#fb923c","font-size":"11"},"rate cm/min"));
 box.replaceChildren(svg);box.append(`${lo.toFixed(1)}–${hi.toFixed(1)} cm · latest rise ${esc(rates[rates.length-1])} cm/min`);
}
function playAlert(key){if(!audioEnabled||key===lastSosKey)return;lastSosKey=key;try{const ctx=new AudioContext(),osc=ctx.createOscillator(),gain=ctx.createGain();osc.frequency.value=880;gain.gain.value=.12;osc.connect(gain);gain.connect(ctx.destination);osc.start();osc.stop(ctx.currentTime+.35)}catch(_){}}
function render(d){
 document.getElementById("status").textContent=`${d.status.source} · ${d.history.length} packets · malformed ${d.status.malformed}`;
 document.getElementById("demo").textContent=d.status.demo?"Disable multi-node demo":"Enable multi-node demo";
 const scenarioButton=document.getElementById("scenario");
 scenarioButton.textContent=d.scenario.active?`Flood demo running · ${d.scenario.elapsed_seconds}s`:
  d.scenario.complete?"Run Flood + SOS Demo again":"Run Flood + SOS Demo";
 const sos=document.getElementById("sos"),p=d.sos.packet;sos.className=`alert${d.sos.active?" active":""}${d.sos.acknowledged?" acked":""}`;
 if(p){document.getElementById("sosText").textContent=`${d.sos.acknowledged?"ACKNOWLEDGED · ":""}SOS · ${labels[String(p.src_id)]||"NODE "+p.src_id} · seq ${p.seq} · ${p.pc_iso_time}`;
  if(d.sos.active&&!d.sos.acknowledged)playAlert(`${p.src_id}-${p.seq}`)}
 document.getElementById("ack").textContent=d.sos.acknowledged?"SOS acknowledged":"Acknowledge SOS";
 const cards=Object.values(d.nodes).map(n=>{
  const c=document.createElement("article");c.className="card";const line=(text,cls="")=>{const e=document.createElement("div");e.className=cls;e.textContent=text;c.appendChild(e)};
  line(`${labels[String(n.src_id)]||"NODE "+n.src_id} · ${n.hops??0} hop(s) · PDR ${n.pdr_pct??0}%`);
  const age=(Date.now()-Date.parse(n.pc_iso_time||""))/1000;
  line(Number.isFinite(age)&&age<30?"ONLINE":"STALE","muted");
  const level=["NORMAL","WARNING","CRITICAL","SENSOR_ERROR"].includes(n.alert)?n.alert:"SENSOR_ERROR";
  line(`${esc(n.stage_cm)} cm · ${level}`,"stage "+level);
  line(`Rise ${esc(n.rate_cm_min)} cm/min · battery ${esc(n.vbat_mv)} mV`);
  line(`RSSI ${esc(n.rssi_dbm)} dBm · SNR ${esc(n.snr_db)} dB · next ${esc(n.next_hop)} · FADCR ${esc(n.fadcr_cost)}`);
  line(`GPS ${n.gps_ok?`${esc(n.lat)}, ${esc(n.lon)} (${esc(n.sats)} sats)`:"No fix"}`);
  const badges=document.createElement("div");badges.className="badges";
  for(const [name,ok] of Object.entries(n.sensor_health||{})){const b=document.createElement("span");b.className=`badge ${ok?"ok":"fail"}`;
   b.textContent=`${name}: ${ok?"OK":"FAULT"}`;badges.appendChild(b)}c.appendChild(badges);return c;
 });
 document.getElementById("cards").replaceChildren(...cards);renderTopology(d.nodes);renderMap(d.history);renderTrends(d.history);
 document.getElementById("rows").replaceChildren(...d.history.slice().reverse().slice(0,24).map(n=>{
  const tr=document.createElement("tr"),vals=[n.pc_iso_time,n.event,labels[String(n.src_id)]||`NODE ${n.src_id}`,n.seq,
   n.stage_cm==null?"—":`${n.stage_cm} cm`,n.rate_cm_min==null?"—":`${n.rate_cm_min} cm/min`,
   n.next_hop,n.hops,`${n.rssi_dbm} / ${n.snr_db}`,n.fadcr_cost,n.pdr_pct==null?"—":`${n.pdr_pct}%`];
  vals.forEach((v,i)=>{const td=document.createElement("td");td.textContent=esc(v);if(i===1&&n.event==="rx_sos")td.className="SOS_EMERGENCY";tr.appendChild(td)});return tr;
 }));
}
async function request(path,method="GET"){const r=await fetch(path,{method});if(!r.ok)throw Error(`HTTP ${r.status}`);return r.json()}
async function postJson(path,payload){const r=await fetch(path,{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(payload)});
 if(!r.ok){const detail=await r.json().catch(()=>({error:`HTTP ${r.status}`}));throw Error(detail.error||`HTTP ${r.status}`)}return r.json()}
function renderReplay(r){
 const file=document.getElementById("replayFile"),known=[...file.options].map(o=>o.value);
 for(const name of r.files||[])if(!known.includes(name)){const option=document.createElement("option");option.value=name;option.textContent=name;file.appendChild(option)}
 if(r.file)file.value=r.file;
 const seek=document.getElementById("replaySeek");seek.max=Math.max(0,r.count-1);seek.value=Math.max(0,r.index);
 document.getElementById("replayPosition").textContent=r.count?`${r.index+1} / ${r.count} · ${r.file}`:"No replay loaded";
 document.getElementById("replayPlay").textContent=r.playing?"Pause":"Play";
 document.getElementById("replaySpeed").value=String(r.speed||1);
}
async function load(){try{const d=await request("/api/state");render(d);renderReplay(await request("/api/replay"))}
 catch(e){document.getElementById("status").textContent="Dashboard API unavailable"}}
async function replayAction(action,extra={}){try{const result=await postJson("/api/replay",{action,...extra});render(result.state);renderReplay(result.replay)}
 catch(e){document.getElementById("status").textContent=e.message}}
document.getElementById("replayLoad").addEventListener("click",()=>replayAction("load",{file:document.getElementById("replayFile").value}));
document.getElementById("replayPlay").addEventListener("click",()=>replayAction(
 document.getElementById("replayPlay").textContent==="Pause"?"pause":"play"));
document.getElementById("replaySpeed").addEventListener("change",e=>replayAction("speed",{speed:e.target.value}));
document.getElementById("replaySeek").addEventListener("change",e=>replayAction("seek",{index:e.target.value}));
document.getElementById("scenario").addEventListener("click",async()=>{
 try{const result=await postJson("/api/scenario",{});render(result.state)}
 catch(e){document.getElementById("status").textContent=e.message}});
document.getElementById("export").addEventListener("click",()=>{window.location.href="/api/report?format=html"});
document.getElementById("demo").addEventListener("click",async()=>{try{render(await request("/api/demo","POST"));load()}catch(_){load()}});
document.getElementById("ack").addEventListener("click",async()=>{try{render(await request("/api/ack","POST"));load()}catch(_){load()}});
document.getElementById("audio").addEventListener("click",()=>{audioEnabled=true;document.getElementById("audio").textContent="SOS audio enabled"});
setInterval(load,1000);
request("/api/replay").then(renderReplay).catch(()=>{});load();
</script></body></html>"""


def dashboard_payload():
    service_scenario()
    service_replay()
    with LOCK:
        payload = {"status": dict(STATE), "nodes": dict(NODES),
                   "history": list(HISTORY),
                   "sos": {**SOS, "packet": dict(SOS["packet"]) if SOS["packet"] else None}}
    payload["replay"] = replay_status()
    payload["scenario"] = scenario_status()
    return payload


def report_payload():
    current = dashboard_payload()
    alerts = [packet for packet in current["history"]
              if packet.get("event") in ("rx_sos", "rx_ack")]
    return {
        "generated_at": datetime.now().isoformat(timespec="seconds"),
        "source": current["status"]["source"],
        "nodes": list(current["nodes"].values()),
        "sos": current["sos"],
        "alert_history": alerts,
    }


def report_html(report):
    node_rows = []
    for node in report["nodes"]:
        health = ", ".join(
            f"{name} {'OK' if healthy else 'FAULT'}"
            for name, healthy in node.get("sensor_health", {}).items()
        )
        node_rows.append(
            "<tr><td>{}</td><td>{}</td><td>{}%</td><td>{}</td><td>{}</td></tr>".format(
                html.escape(str(node.get("src_id", ""))),
                html.escape(str(node.get("alert", ""))),
                html.escape(str(node.get("pdr_pct", 0))),
                html.escape(health),
                html.escape(str(node.get("vbat_mv", ""))),
            )
        )
    alert_rows = [
        "<li><strong>{}</strong> · node {} · seq {} · hops {} · {}</li>".format(
            html.escape(str(packet.get("event", ""))),
            html.escape(str(packet.get("src_id", ""))),
            html.escape(str(packet.get("seq", ""))),
            html.escape(str(packet.get("hops", ""))),
            html.escape(str(packet.get("pc_iso_time", ""))),
        )
        for packet in report["alert_history"]
    ]
    return """<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Swarm Snapshot Report</title>
<style>body{{font:16px system-ui;max-width:1000px;margin:32px auto;padding:0 16px;color:#172536}}
table{{width:100%;border-collapse:collapse}}th,td{{text-align:left;padding:10px;border-bottom:1px solid #ccd5df}}
header,section{{margin:24px 0}}.muted{{color:#526579}}</style>
<header><h1>Off-Grid Swarm · Snapshot Report</h1><p class="muted">Generated {generated} · Source: {source}</p></header>
<section><h2>Node health and delivery</h2><table><thead><tr><th>Node ID</th><th>Alert</th>
<th>PDR</th><th>Sensor health</th><th>Battery (mV)</th></tr></thead><tbody>{nodes}</tbody></table></section>
<section><h2>SOS / ACK alert history</h2><ol>{alerts}</ol></section>
<p>SOS state: {sos_state}. Prototype telemetry is not a certified flood-warning service.</p>
</html>""".format(
        generated=html.escape(report["generated_at"]),
        source=html.escape(report["source"]),
        nodes="".join(node_rows) or "<tr><td colspan=\"5\">No node telemetry recorded</td></tr>",
        alerts="".join(alert_rows) or "<li>No SOS/ACK events recorded</li>",
        sos_state="acknowledged" if report["sos"]["acknowledged"] else
        "active" if report["sos"]["active"] else "none",
    )


def create_server(host="127.0.0.1", port=8050):
    class Handler(BaseHTTPRequestHandler):
        def send_json(self, payload=None, status_code=200):
            if payload is None:
                payload = dashboard_payload()
            body = json.dumps(payload, allow_nan=False).encode("utf-8")
            self.send_response(status_code)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def send_error_json(self, status_code, message):
            self.send_json({"error": message}, status_code)

        def do_GET(self):
            route = urlparse(self.path)
            if route.path in ("/api", "/api/state"):
                self.send_json()
                return
            if route.path == "/api/replay":
                query = parse_qs(route.query)
                if query.get("file"):
                    try:
                        start_replay(query["file"][0])
                    except (OSError, ValueError) as exc:
                        self.send_error_json(400, str(exc))
                        return
                self.send_json({"replay": replay_status()})
                return
            if route.path == "/api/report":
                report = report_payload()
                if parse_qs(route.query).get("format", ["html"])[0] == "json":
                    body = json.dumps(report, allow_nan=False, indent=2).encode("utf-8")
                    content_type = "application/json; charset=utf-8"
                    filename = "off-grid-swarm-snapshot.json"
                else:
                    body = report_html(report).encode("utf-8")
                    content_type = "text/html; charset=utf-8"
                    filename = "off-grid-swarm-snapshot.html"
                self.send_response(200)
                self.send_header("Content-Type", content_type)
                self.send_header("Content-Disposition", f'attachment; filename="{filename}"')
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)
                return
            if route.path != "/":
                self.send_error(404)
                return
            body = HTML.encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def do_POST(self):
            route = urlparse(self.path)
            try:
                length = int(self.headers.get("Content-Length", "0"))
                payload = json.loads(self.rfile.read(length)) if length else {}
                if not isinstance(payload, dict):
                    raise ValueError("Request body must be a JSON object.")
            except (TypeError, ValueError, json.JSONDecodeError) as exc:
                self.send_error_json(400, f"Invalid JSON request: {exc}")
                return
            if route.path == "/api/replay":
                try:
                    status = control_replay(payload)
                except (OSError, ValueError) as exc:
                    self.send_error_json(400, str(exc))
                    return
                self.send_json({"replay": status, "state": dashboard_payload()})
                return
            if route.path == "/api/scenario":
                scenario = start_scenario()
                self.send_json({"scenario": scenario, "state": dashboard_payload()})
                return
            if route.path not in ("/api/demo", "/api/ack"):
                self.send_error(404)
                return
            if route.path == "/api/demo":
                with REPLAY_LOCK:
                    REPLAY["active"] = False
                    REPLAY["playing"] = False
                with SCENARIO_LOCK:
                    SCENARIO.update({"active": False, "complete": False, "started_at": None})
                with LOCK:
                    STATE["demo"] = not STATE["demo"]
            else:
                with LOCK:
                    if SOS["active"]:
                        SOS["acknowledged"] = True
            self.send_json()

        def log_message(self, fmt, *values):
            print("[HTTP] " + fmt % values)

    return ThreadingHTTPServer((host, port), Handler)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="Gateway serial port (auto-detect one supported device if omitted)")
    parser.add_argument("--http-port", type=int, default=8050)
    parser.add_argument("--demo", action="store_true", help="Start with simulated telemetry enabled")
    args = parser.parse_args()
    STATE["demo"] = args.demo
    threading.Thread(target=telemetry_worker, args=(args.port,), daemon=True).start()

    server = create_server("127.0.0.1", args.http_port)
    print(f"[DASHBOARD] Open http://localhost:{args.http_port} (Ctrl+C to stop)")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n[DASHBOARD] Stopped.")
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
