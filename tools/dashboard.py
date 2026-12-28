import csv, json, sys, threading
from collections import deque
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
try:
    import serial
except ImportError:
    serial = None

PORT = sys.argv[1] if len(sys.argv) > 1 else "COM6"
ROOT = Path(__file__).resolve().parent.parent
BENCH = ROOT / "benchmarks"
BENCH.mkdir(exist_ok=True)
HISTORY = deque(maxlen=120)
NODES = {}
STATUS = {"source": f"Serial {PORT}"}

HTML = """<!doctype html><html><head><meta charset="utf-8"><title>Off-Grid Swarm Control Room</title>
<style>body{font-family:system-ui;background:#0b111a;color:#e6edf3;padding:20px}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(260px,1fr));gap:16px;margin:16px 0}.card{background:#111827;border:1px solid #1f2937;border-radius:10px;padding:16px}.val{font-size:26px;font-weight:700}.NORMAL{color:#34d399}.WARNING{color:#fbbf24}.CRITICAL{color:#f87171}.SENSOR_ERROR{color:#9ca3af}table{width:100%;border-collapse:collapse;background:#111827;font-size:13px}th,td{padding:8px 12px;border-bottom:1px solid #1f2937;text-align:left}</style></head>
<body><h2>OFF-GRID SWARM MESH BUOY-BOTS <small id="st"></small></h2><div class="grid" id="cards"></div>
<table><thead><tr><th>Time</th><th>Node</th><th>Seq</th><th>Hops</th><th>Stage (cm)</th><th>Rate</th><th>Tilt</th><th>RSSI/SNR</th><th>GPS</th><th>Alert</th></tr></thead><tbody id="rows"></tbody></table>
<script>async function load(){const r=await fetch("/api");const d=await r.json();document.getElementById("st").textContent=" | "+d.status.source+" ("+d.history.length+" pkts)";document.getElementById("cards").innerHTML=Object.values(d.nodes).map(n=>`<div class="card"><div>BUOY_${String(n.src_id).padStart(2,"0")} | Hops:${n.hops} | Fault:0x${(n.fault||0).toString(16)}</div><div class="val ${n.alert}">${n.stage_cm??"N/A"} cm (${n.alert})</div><div>RSSI:${n.rssi_dbm}dBm SNR:${n.snr_db}dB Tilt:${n.tilt_deg??"N/A"} deg</div><div>GPS:${n.gps_ok?n.lat+", "+n.lon:"No Fix"}</div></div>`).join("");document.getElementById("rows").innerHTML=d.history.slice().reverse().slice(0,20).map(x=>`<tr><td>${x.pc_iso_time||""}</td><td>BUOY_${String(x.src_id).padStart(2,"0")}</td><td>${x.seq}</td><td>${x.hops}</td><td>${x.stage_cm??"-"}</td><td>${x.rate_cm_min??"-"}</td><td>${x.tilt_deg??"-"}</td><td>${x.rssi_dbm}/${x.snr_db}</td><td>${x.gps_ok?x.lat+","+x.lon:"-"}</td><td class="${x.alert}">${x.alert}</td></tr>`).join("")}setInterval(load,1500);load();</script></body></html>"""

def add(p):
    if p.get("event") != "rx_telemetry": return
    p.setdefault("pc_iso_time", datetime.now().isoformat(timespec="seconds"))
    HISTORY.append(p)
    NODES[str(p["src_id"])] = p

def worker():
    if serial:
        try:
            with serial.Serial(PORT, 115200, timeout=1) as ser:
                while True:
                    line = ser.readline().decode("utf-8", errors="replace").strip()
                    if line.startswith("{"):
                        try: add(json.loads(line))
                        except Exception: pass
        except Exception:
            pass
    csvs = sorted(BENCH.glob("swarm_run_*.csv"), key=lambda x: x.stat().st_mtime)
    if csvs:
        STATUS["source"] = f"CSV Replay ({csvs[-1].name})"
        for row in csv.DictReader(open(csvs[-1], newline="")):
            row.update({"event":"rx_telemetry","src_id":int(row["src_id"]),"hops":int(row["hops"]),"seq":int(row["seq"]),"fault":int(row["fault"]),"gps_ok":str(row["gps_ok"]).lower()=="true"})
            add(row)

class H(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        if self.path == "/api":
            self.send_header("Content-Type", "application/json")
            self.end_headers()
            self.wfile.write(json.dumps({"status":STATUS,"nodes":NODES,"history":list(HISTORY)}).encode())
        else:
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.end_headers()
            self.wfile.write(HTML.encode())
    def log_message(self, *a): pass

threading.Thread(target=worker, daemon=True).start()
print("[DASHBOARD] Open http://localhost:8050 in your browser (Ctrl+C to stop)")
ThreadingHTTPServer(("127.0.0.1", 8050), H).serve_forever()
