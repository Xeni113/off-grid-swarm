#!/usr/bin/env python3
"""Offline-first local dashboard for Gateway telemetry or simulated demo data."""

import argparse
import json
import math
import threading
import time
from collections import deque
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    serial = None
    list_ports = None


FAULTS = ((0x01, "Ultrasonic"), (0x02, "IMU"), (0x04, "Barometer"),
          (0x08, "GPS"), (0x10, "LoRa"))
USB_IDS = {(0x10C4, 0xEA60), (0x1A86, 0x7523), (0x1A86, 0x55D4)}
LOCK = threading.Lock()
HISTORY = deque(maxlen=240)
NODES = {}
STATE = {"source": "Waiting for serial or demo", "connected": False, "demo": False,
         "malformed": 0}
SEQUENCES = {}


def detect_port(requested):
    if requested or list_ports is None:
        return requested
    ports = [p for p in list_ports.comports()
             if (p.vid, p.pid) in USB_IDS or any(n in (p.description or "").lower()
                                                for n in ("cp210", "ch340", "ch910"))]
    return ports[0].device if len(ports) == 1 else None


def add_packet(packet):
    if packet.get("event") != "rx_telemetry":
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
    state = SEQUENCES.setdefault(src, {"last": None, "received": 0, "expected": 0})
    if not packet.get("dup", False):
        state["received"] += 1
        if state["last"] is None:
            state["last"] = seq
            state["expected"] = 1
        else:
            delta = (seq - state["last"]) & 0xFFFFFFFF
            if 0 < delta < 0x80000000:
                state["expected"] += delta
                state["last"] = seq
    packet["pdr_pct"] = round(100.0 * state["received"] / state["expected"], 1) if state["expected"] else 0
    packet["expected_packets"] = state["expected"]
    packet["lost_packets"] = max(0, state["expected"] - state["received"])
    packet["sensor_health"] = {name: not bool(fault & bit) for bit, name in FAULTS}
    with LOCK:
        HISTORY.append(packet)
        NODES[str(src)] = packet


def demo_packet(index):
    t = index / 8.0
    stage = round(39 + 34 * (0.5 + 0.5 * math.sin(t / 8)), 1)
    alert = "CRITICAL" if stage >= 70 else "WARNING" if stage >= 50 else "NORMAL"
    return {
        "event": "rx_telemetry", "gateway_id": 0, "src_id": 1 + index % 2,
        "last_hop": 1 + index % 2, "hops": index % 3, "ttl": 3,
        "seq": index, "rssi_dbm": -63 - (index % 25), "snr_db": 8.5 - (index % 5),
        "alert": alert, "fault": 0x08 if index % 19 == 0 else 0,
        "vbat_mv": 3850, "dist_cm": round(100 - stage, 1),
        "stage_cm": stage, "rate_cm_min": round(0.7 * math.cos(t / 8), 2),
        "temp_c": 24.7, "press_hpa": 1007.2, "tilt_deg": 2.8,
        "motion_g": 0.04, "gps_ok": index % 19 != 0,
        "sats": 7, "lat": 26.1445, "lon": 91.7362,
    }


def telemetry_worker(port):
    serial_port = None
    next_demo = 0.0
    demo_index = 0
    while True:
        with LOCK:
            demo_mode = STATE["demo"]
        if demo_mode:
            if serial_port is not None:
                serial_port.close()
                serial_port = None
            if time.monotonic() >= next_demo:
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
<title>Off-Grid Swarm | Local Control Room</title>
<style>
:root{color-scheme:dark;font:15px system-ui;background:#0b111a;color:#e5edf5}
body{margin:0 auto;padding:24px;max-width:1320px}header{display:flex;justify-content:space-between;align-items:center;gap:12px}
h1{font-size:1.35rem;margin:0}small,.muted{color:#9ba9b9}button{background:#1d4ed8;color:#fff;border:0;border-radius:7px;padding:10px 14px;cursor:pointer}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(280px,1fr));gap:14px;margin:20px 0}
.card{background:#111c29;border:1px solid #28384a;border-radius:12px;padding:17px}.stage{font-size:1.8rem;font-weight:700;margin:8px 0}
.NORMAL{color:#34d399}.WARNING{color:#fbbf24}.CRITICAL{color:#fb7185}.SENSOR_ERROR{color:#cbd5e1}
.badges{display:flex;flex-wrap:wrap;gap:6px;margin-top:12px}.badge{background:#263548;border-radius:12px;padding:4px 8px;font-size:.8rem}
.ok{color:#6ee7b7}.fail{color:#fca5a5}table{width:100%;border-collapse:collapse;background:#111c29;border-radius:10px;overflow:hidden}
td,th{text-align:left;padding:9px;border-bottom:1px solid #263548}footer{margin-top:12px;color:#93a4b7}
</style></head>
<body><header><div><h1>OFF-GRID SWARM · LOCAL CONTROL ROOM</h1><small id="status">Connecting…</small></div>
<button id="demo" type="button">Enable demo data</button></header>
<section class="grid" id="cards" aria-live="polite"></section>
<h2>Recent telemetry</h2><table><thead><tr><th>Time</th><th>Node</th><th>Seq</th><th>Stage</th><th>Rise rate</th><th>Hops</th><th>RSSI / SNR</th><th>GPS</th><th>Alert</th></tr></thead>
<tbody id="rows"></tbody></table><footer>Offline page; all rendering and assets are served locally. Prototype telemetry is not a certified flood warning service.</footer>
<script>
const esc=v=>v==null?"—":String(v);
function render(d){
 document.getElementById("status").textContent=`${d.status.source} · ${d.history.length} recent packets · malformed ${d.status.malformed}`;
 const btn=document.getElementById("demo");btn.textContent=d.status.demo?"Disable demo data":"Enable demo data";
 document.getElementById("cards").replaceChildren(...Object.values(d.nodes).map(n=>{
  const c=document.createElement("article");c.className="card";
  const gps=n.gps_ok?`${esc(n.lat)}, ${esc(n.lon)} (${esc(n.sats)} sats)`:"No fix";
  const line=(text,cls="")=>{const el=document.createElement("div");el.className=cls;el.textContent=text;c.appendChild(el)};
  line(`BUOY ${String(n.src_id).padStart(2,"0")} · ${n.hops??0} hop(s) · PDR ${n.pdr_pct??0}%`);
  const level=["NORMAL","WARNING","CRITICAL","SENSOR_ERROR"].includes(n.alert)?n.alert:"SENSOR_ERROR";
  line(`${esc(n.stage_cm)} cm · ${level}`,"stage "+level);
  line(`Rate ${esc(n.rate_cm_min)} cm/min · battery ${esc(n.vbat_mv)} mV`);
  line(`RSSI ${esc(n.rssi_dbm)} dBm · SNR ${esc(n.snr_db)} dB · last hop ${esc(n.last_hop)}`);
  line(`GPS ${gps}`);
  const badges=document.createElement("div");badges.className="badges";
  for(const [name,ok] of Object.entries(n.sensor_health||{})){const item=document.createElement("span");item.className=`badge ${ok?"ok":"fail"}`;item.textContent=`${name}: ${ok?"OK":"FAULT"}`;badges.appendChild(item)}
  c.appendChild(badges);
  return c;
 }));
 document.getElementById("rows").replaceChildren(...d.history.slice().reverse().slice(0,24).map(n=>{
  const tr=document.createElement("tr");const vals=[n.pc_iso_time,`BUOY ${n.src_id}`,n.seq,
   n.stage_cm==null?"—":`${n.stage_cm} cm`,n.rate_cm_min==null?"—":`${n.rate_cm_min} cm/min`,
   n.hops,`${n.rssi_dbm} / ${n.snr_db}`,n.gps_ok?`${n.lat}, ${n.lon}`:"—",n.alert];
  for(let i=0;i<vals.length;i++){const td=document.createElement("td");td.textContent=esc(vals[i]);if(i===8)td.className=n.alert||"";tr.appendChild(td)}
  return tr;
 }));
}
async function load(){try{const r=await fetch("/api");render(await r.json())}catch(e){document.getElementById("status").textContent="Dashboard API unavailable"}}
document.getElementById("demo").addEventListener("click",async()=>{const r=await fetch("/api/demo",{method:"POST"});render(await r.json())});
setInterval(load,1000);load();
</script></body></html>"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="Gateway serial port (auto-detect one supported device if omitted)")
    parser.add_argument("--http-port", type=int, default=8050)
    parser.add_argument("--demo", action="store_true", help="Start with simulated telemetry enabled")
    args = parser.parse_args()
    STATE["demo"] = args.demo
    threading.Thread(target=telemetry_worker, args=(args.port,), daemon=True).start()

    class Handler(BaseHTTPRequestHandler):
        def send_json(self, status_code=200):
            with LOCK:
                payload = {"status": dict(STATE), "nodes": dict(NODES), "history": list(HISTORY)}
            body = json.dumps(payload, allow_nan=False).encode("utf-8")
            self.send_response(status_code)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            if self.path == "/api":
                self.send_json()
                return
            if self.path != "/":
                self.send_error(404)
                return
            body = HTML.encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def do_POST(self):
            if self.path != "/api/demo":
                self.send_error(404)
                return
            with LOCK:
                STATE["demo"] = not STATE["demo"]
            self.send_json()

        def log_message(self, fmt, *values):
            print("[HTTP] " + fmt % values)

    server = ThreadingHTTPServer(("127.0.0.1", args.http_port), Handler)
    print(f"[DASHBOARD] Open http://localhost:{args.http_port} (Ctrl+C to stop)")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n[DASHBOARD] Stopped.")
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
