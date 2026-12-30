"""Hardware-free tests for V3 gateway parsing, PDR, and dashboard APIs."""

import csv
import json
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from urllib.request import Request, urlopen

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from tools import dashboard
from tools import gateway_logger


class GatewayParsingTests(unittest.TestCase):
    def test_v3_gateway_json_and_sequence_gap_pdr(self):
        packet = gateway_logger.parse_gateway_json(json.dumps({
            "event": "rx_telemetry", "pkt_type": 1, "src_id": 2, "seq": 10,
            "next_hop": 201, "fadcr_cost": 0.234, "hops": 1, "rssi_dbm": -75,
            "snr_db": 7.5, "vbat_mv": 3800, "fault": 0, "stage_cm": 52.4,
            "rate_cm_min": 0.8, "lat": 26.1, "lon": 91.7,
        }))
        self.assertEqual(packet["next_hop"], 201)
        self.assertEqual(packet["seq"], 10)
        stats = {}
        self.assertEqual(gateway_logger.update_pdr(stats, packet), (100.0, 1, 0))
        packet["seq"] = 12
        pdr, expected, lost = gateway_logger.update_pdr(stats, packet)
        self.assertAlmostEqual(pdr, 66.66666666666667)
        self.assertEqual((expected, lost), (3, 1))
        sos = gateway_logger.parse_gateway_json(
            '{"event":"rx_sos","pkt_type":2,"src_id":2,"seq":13}')
        self.assertEqual(sos["event"], "rx_sos")
        self.assertEqual(gateway_logger.update_pdr(stats, sos), (pdr, expected, lost))


class DashboardApiTests(unittest.TestCase):
    def test_state_replay_scenario_and_export_endpoints(self):
        with dashboard.LOCK:
            dashboard.HISTORY.clear()
            dashboard.NODES.clear()
            dashboard.SEQUENCES.clear()
            dashboard.SOS.update({"active": False, "acknowledged": False, "packet": None})
            dashboard.STATE.update({"source": "test", "connected": False, "demo": False, "malformed": 0})
        old_benchmarks_dir = dashboard.BENCHMARKS_DIR
        with tempfile.TemporaryDirectory() as temp_dir:
            dashboard.BENCHMARKS_DIR = Path(temp_dir)
            replay_path = Path(temp_dir) / "replay.csv"
            fields = ["event", "pkt_type", "src_id", "dst_id", "last_hop",
                      "next_hop", "hops", "seq", "rssi_dbm", "snr_db",
                      "fadcr_cost", "alert", "fault", "vbat_mv", "stage_cm",
                      "rate_cm_min", "gps_ok", "lat", "lon", "pc_iso_time"]
            rows = [
                {"event": "rx_telemetry", "pkt_type": 1, "src_id": 1,
                 "seq": 10, "alert": "NORMAL", "fault": 0, "vbat_mv": 3800,
                 "stage_cm": 35, "gps_ok": "true", "lat": 26.185, "lon": 91.746},
                {"event": "rx_sos", "pkt_type": 2, "src_id": 1,
                 "seq": 77, "last_hop": 1, "hops": 0, "alert": "SOS_EMERGENCY"},
                {"event": "rx_sos", "pkt_type": 2, "src_id": 1,
                 "seq": 77, "last_hop": 201, "hops": 1, "alert": "SOS_EMERGENCY"},
                {"event": "rx_ack", "pkt_type": 3, "src_id": 0,
                 "dst_id": 1, "seq": 77, "alert": "ACK"},
            ]
            with replay_path.open("w", newline="", encoding="utf-8") as output:
                writer = csv.DictWriter(output, fieldnames=fields)
                writer.writeheader()
                writer.writerows(rows)
            model_path = Path(temp_dir) / "fadcr_comparison.csv"
            with model_path.open("w", newline="", encoding="utf-8") as output:
                writer = csv.DictWriter(
                    output, fieldnames=["algorithm", "scenario", "source_id",
                                        "route", "route_cost", "hops", "pdr_pct"])
                writer.writeheader()
                writer.writerow({"algorithm": "fadcr", "scenario": "Baseline Calm",
                                 "source_id": 3, "route": "3-1-0",
                                 "route_cost": 0.234, "hops": 2, "pdr_pct": 75})

            server = dashboard.create_server("127.0.0.1", 0)
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            base = "http://127.0.0.1:%d" % server.server_address[1]
            try:
                with urlopen(base + "/", timeout=3) as response:
                    page = response.read().decode("utf-8")
                    self.assertIn('id="topology"', page)
                    self.assertIn("Run Flood + SOS Demo", page)
                    self.assertNotIn("https://", page)
                with urlopen(base + "/api/state", timeout=3) as response:
                    self.assertIn("nodes", json.loads(response.read()))
                with urlopen(base + "/api/replay", timeout=3) as response:
                    files = json.loads(response.read())["replay"]["files"]
                    self.assertIn("replay.csv", files)
                    self.assertIn("fadcr_comparison.csv", files)
                request = Request(
                    base + "/api/replay", data=json.dumps(
                        {"action": "load", "file": "fadcr_comparison.csv"}).encode("utf-8"),
                    headers={"Content-Type": "application/json"}, method="POST")
                with urlopen(request, timeout=3) as response:
                    model_replay = json.loads(response.read())
                self.assertEqual(model_replay["state"]["nodes"]["3"]["pdr_pct"], 75.0)
                request = Request(
                    base + "/api/replay", data=json.dumps(
                        {"action": "load", "file": "replay.csv"}).encode("utf-8"),
                    headers={"Content-Type": "application/json"}, method="POST")
                with urlopen(request, timeout=3) as response:
                    loaded = json.loads(response.read())
                self.assertEqual(loaded["replay"]["count"], 4)
                self.assertEqual(loaded["state"]["nodes"]["1"]["stage_cm"], 35.0)
                request = Request(
                    base + "/api/replay", data=json.dumps(
                        {"action": "speed", "speed": 20}).encode("utf-8"),
                    headers={"Content-Type": "application/json"}, method="POST")
                with urlopen(request, timeout=3) as response:
                    self.assertEqual(json.loads(response.read())["replay"]["speed"], 20)
                request = Request(
                    base + "/api/replay", data=json.dumps(
                        {"action": "play"}).encode("utf-8"),
                    headers={"Content-Type": "application/json"}, method="POST")
                with urlopen(request, timeout=3) as response:
                    self.assertTrue(json.loads(response.read())["replay"]["playing"])
                request = Request(
                    base + "/api/replay", data=json.dumps(
                        {"action": "pause"}).encode("utf-8"),
                    headers={"Content-Type": "application/json"}, method="POST")
                with urlopen(request, timeout=3) as response:
                    self.assertFalse(json.loads(response.read())["replay"]["playing"])
                request = Request(
                    base + "/api/replay", data=json.dumps(
                        {"action": "seek", "index": 3}).encode("utf-8"),
                    headers={"Content-Type": "application/json"}, method="POST")
                with urlopen(request, timeout=3) as response:
                    replayed = json.loads(response.read())
                self.assertTrue(replayed["state"]["sos"]["acknowledged"])
                self.assertEqual(replayed["state"]["history"][-1]["event"], "rx_ack")
                with urlopen(base + "/api/report?format=html", timeout=3) as response:
                    self.assertIn("Snapshot Report", response.read().decode("utf-8"))
                request = Request(base + "/api/scenario", data=b"{}",
                                  headers={"Content-Type": "application/json"}, method="POST")
                with urlopen(request, timeout=3) as response:
                    scenario = json.loads(response.read())
                self.assertTrue(scenario["scenario"]["active"])
                self.assertEqual(scenario["state"]["nodes"]["1"]["stage_cm"], 35.0)
                self.assertAlmostEqual(scenario["state"]["nodes"]["1"]["lat"], 26.185)
                scenario_started = dashboard.SCENARIO["started_at"]
                for elapsed in (5, 10, 15):
                    dashboard.service_scenario(now=scenario_started + elapsed)
                drifting = dashboard.dashboard_payload()["nodes"]["1"]
                self.assertEqual((drifting["next_hop"], drifting["rssi_dbm"]), (201, -96))
                dashboard.service_scenario(now=scenario_started + 20)
                warning = dashboard.dashboard_payload()["nodes"]["1"]
                self.assertEqual((warning["stage_cm"], warning["alert"]), (54.0, "WARNING"))
                for elapsed in (25, 30, 35, 40, 45, 50, 55, 60):
                    dashboard.service_scenario(now=scenario_started + elapsed)
                finished = dashboard.dashboard_payload()
                buoy = finished["nodes"]["1"]
                self.assertEqual((buoy["stage_cm"], buoy["alert"], buoy["next_hop"]),
                                 (74.0, "CRITICAL", 201))
                sos_packets = [p for p in finished["history"] if p["event"] == "rx_sos"]
                self.assertTrue(any(p["last_hop"] == 201 and p["hops"] == 1 for p in sos_packets))
                self.assertTrue(finished["sos"]["acknowledged"])
                self.assertTrue(finished["scenario"]["complete"])
            finally:
                server.shutdown()
                server.server_close()
                thread.join(timeout=3)
                dashboard.BENCHMARKS_DIR = old_benchmarks_dir
                with dashboard.LOCK:
                    dashboard.HISTORY.clear()
                    dashboard.NODES.clear()
                    dashboard.SEQUENCES.clear()
                    dashboard.SOS.update({"active": False, "acknowledged": False, "packet": None})
                    dashboard.STATE.update({"source": "Waiting for serial or demo", "connected": False,
                                            "demo": False, "malformed": 0})
                with dashboard.REPLAY_LOCK:
                    dashboard.REPLAY.update({"active": False, "file": None, "packets": [],
                                             "index": -1, "playing": False, "speed": 1,
                                             "next_tick": 0.0})
                with dashboard.SCENARIO_LOCK:
                    dashboard.SCENARIO.update({"active": False, "complete": False,
                                               "started_at": None, "next_sample": 0,
                                               "sample_index": 0, "emitted": set()})


if __name__ == "__main__":
    unittest.main()
