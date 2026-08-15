import argparse
import json
import math
import random
import time
from typing import Dict, List, Optional, Tuple, Any

from fadcr import FadcrRouter, demo as fadcr_demo

# ==============================================================================
# Simulation Configurations
# ==============================================================================
LORA_RANGE_M = 800.0        # Transmission range with 100% reliability (diminishing after)
LORA_TX_TIME_MS = 120       # Time on-air for a LoRa telemetry packet
MIN_BACKOFF_MS = 100        # Minimum CSMA backoff
MAX_BACKOFF_MS = 500        # Maximum CSMA backoff
MAX_HOPS = 5                # Hop routing limit

# FADCR routing (Phase 1 plumbing: mode option only; route-aware forwarding
# lands in a later phase per docs/FADCR_FORWARDING_INTEGRATION_PLAN.md)
ROUTE_ADV_PERIOD_MS = 600000   # gateway route-advertisement period (10 min, MESH_PROTOCOL §3)
ROUTE_ADV_MAX_HOPS = 8         # advertisement propagation hop budget
FLOOD_TAG = "FLOOD"            # explicit flood-fallback marker on packets

# Node roles (V1 digital twin: buoy / anchor / gateway)
ROLE_BUOY = "BUOY"
ROLE_ANCHOR = "ANCHOR"
ROLE_GATEWAY = "GATEWAY"

# Energy model (V1: 2 x 3200 mAh LiFePO4, TPS61023 boost)
NODE_BATTERY_MAH = 6400.0
TX_COST_MAH = 0.0067          # 120 mA x 0.2 s on-air
RX_COST_MAH = 0.0028          # 20 mA x 0.5 s receive
SLEEP_COST_MAH_PER_MIN = 0.00025  # 15 uA deep sleep

# Flood / drift model
FLOOD_CURRENT_MPS = 0.5       # nominal flood current (buoys only)
FLOOD_DURATION_MS = 120000    # flood episode length in the one-shot demo
NODE_FAIL_P_CYCLE = 0.002     # random hardware failure probability per report cycle

# Geographic Node Layout: (Node_ID, X_meters, Y_meters, Role)
NODE_LAYOUT = [
    ("BB01", 0.0,     0.0,   ROLE_BUOY),    # drifting sensor source
    ("BB02", 600.0,   0.0,   ROLE_ANCHOR),  # fixed relay
    ("BB03", 500.0,   400.0, ROLE_ANCHOR),  # fixed relay (alternative path)
    ("BB04", 1200.0,  0.0,   ROLE_BUOY),    # drifting relay/source
    ("BB05", 1800.0,  100.0, ROLE_ANCHOR),  # fixed relay
    ("GATEWAY", 2300.0, 0.0, ROLE_GATEWAY)  # mesh sink / internet gateway
]

REPORT_INTERVAL_MS = 300000  # 5 min report cadence (matches firmware default)


# ==============================================================================
# Classes Definition
# ==============================================================================
class Packet:
    def __init__(self, origin: str, sender: str, seq: int, hops: int,
                 water: int, battery: int, alarm: bool = False,
                 next_hop: Optional[str] = None, is_adv: bool = False):
        self.origin = origin
        self.sender = sender
        self.seq = seq
        self.hops = hops
        self.water = water
        self.battery = battery
        self.alarm = alarm
        self.next_hop = next_hop      # intended forwarder; None = broadcast/flood
        self.is_adv = is_adv          # True = FADCR route advertisement frame

    def to_dict(self) -> Dict[str, Any]:
        d = {
            "node": self.origin,
            "seq": self.seq,
            "hops": self.hops,
            "water": self.water,
            "battery": self.battery,
            "timestamp": int(time.time())
        }
        if self.next_hop is not None:
            d["next_hop"] = self.next_hop
        return d

    def copy(self):
        p = Packet(self.origin, self.sender, self.seq, self.hops,
                   self.water, self.battery, self.alarm)
        p.next_hop = self.next_hop
        p.is_adv = self.is_adv
        return p


class SimNode:
    def __init__(self, node_id: str, x: float, y: float, role: str,
                 battery_mah: float = NODE_BATTERY_MAH, rng: Optional[random.Random] = None):
        self.node_id = node_id
        self.x = x
        self.y = y
        self.role = role
        self.energy_mah = battery_mah
        self.alive = True
        self.seen_cache = set()          # (origin, seq)
        self.is_transmitting = False
        self.tx_end_time = 0
        self.reports_sent = 0
        self.seq = 0
        self.adv_seq = 0              # route-advertisement sequence (FADCR Phase 2+)
        self.rng = rng if rng is not None else random.Random()
        # FADCR route state (used by sustained scenario for route-aware delivery)
        self.router = FadcrRouter(node_id, self.rng)

    def distance_to(self, other: 'SimNode') -> float:
        return math.sqrt((self.x - other.x) ** 2 + (self.y - other.y) ** 2)

    def consume(self, mah: float) -> None:
        if not self.alive:
            return
        self.energy_mah -= mah
        if self.energy_mah <= 0.0:
            self.energy_mah = 0.0
            self.alive = False

    def apply_drift(self, current_mps: float, interval_s: float, direction_deg: float) -> None:
        """Move a buoy with the flood current; anchors and gateways stay fixed."""
        if self.role != ROLE_BUOY or not self.alive:
            return
        rad = math.radians(direction_deg)
        self.x += math.cos(rad) * current_mps * interval_s
        self.y += math.sin(rad) * current_mps * interval_s

    def make_packet(self, water: int, battery_pct: int, alarm: bool = False) -> Optional['Packet']:
        if not self.alive:
            return None
        self.seq += 1
        return Packet(self.node_id, self.node_id, self.seq, 0, water, battery_pct, alarm)


# ==============================================================================
# Discrete Event Simulator (Digital Twin)
# ==============================================================================
class MeshSimulator:
    def __init__(self, seed: int = 42, layout: Optional[List[Tuple]] = None,
                 routing: str = "flood"):
        if routing not in ("flood", "fadcr"):
            raise ValueError(f"routing must be 'flood' or 'fadcr', got {routing!r}")
        self.rng = random.Random(seed)
        layout = layout or NODE_LAYOUT
        self.nodes = {name: SimNode(name, x, y, role, rng=self.rng)
                      for name, x, y, role in layout}
        self.event_queue = []  # (time_ms, event_type, data)
        self.current_time_ms = 0
        self.gateway_received = []   # {origin, time_ms, hops, packet}
        self.collisions = 0
        self.hop_drops = 0
        self.dead_nodes = []
        self.failure_p_c = NODE_FAIL_P_CYCLE
        self.flood_active_until_ms = 0
        self.cycle_count = 0
        # FADCR forwarding mode. Phase 1: plumbing only — "fadcr" behaves
        # identically to "flood" until route-aware forwarding is implemented.
        self.routing = routing
        self.failovers = 0
        self.flood_fallbacks = 0
        self.adv_count = 0

    # -- event plumbing ------------------------------------------------------
    def add_event(self, time_ms: float, event_type: str, data: Dict[str, Any]):
        self.event_queue.append((time_ms, event_type, data))
        self.event_queue.sort(key=lambda x: x[0])

    def pop_next(self) -> Tuple[float, str, Dict[str, Any]]:
        return self.event_queue.pop(0)

    def calculate_p_drop(self, distance: float) -> float:
        # Logistic curve mapping link quality:
        # Distance <= range: very low loss; beyond range: loss rises rapidly.
        if distance <= LORA_RANGE_M:
            return 0.02  # 2% baseline packet loss
        excess = distance - LORA_RANGE_M
        return 1.0 / (1.0 + math.exp(-excess / 100.0))

    # -- flood one-shot demo (legacy default scenario) ------------------------
    def run(self):
        print("\n" + "=" * 80)
        print("          OFF-GRID SWARM - DISCRETE EVENT MESH SIMULATOR (V1 DIGITAL TWIN)")
        print("=" * 80)

        self.print_topology()
        self.print_link_analysis()

        # One-shot flood alert from BB01 at T = 0 (legacy demo semantics).
        self.flood_active_until_ms = FLOOD_DURATION_MS
        packet = self.nodes["BB01"].make_packet(water=245, battery_pct=88, alarm=True)
        if packet is not None:
            self.add_event(0, "TX_START", {"node_id": "BB01", "packet": packet})

        while self.event_queue and self.current_time_ms < 5000:
            self.current_time_ms, event_type, data = self.pop_next()
            if event_type == "TX_START":
                self.handle_tx_start(data)
            elif event_type == "TX_DONE":
                self.handle_tx_done(data)
            elif event_type == "RX_PACKET":
                self.handle_rx_packet(data)

        self.print_summary()
        return self.gateway_received

    # -- sustained scenario: multi-cycle energy + drift + failure + metrics ---
    def run_sustained(self, cycles: int = 288, report_interval_ms: int = REPORT_INTERVAL_MS,
                      flood_fraction: float = 0.3, verbose: bool = False,
                      routing: Optional[str] = None):
        """Run `cycles` report cycles. Every alive non-gateway node reports each
        cycle; buoys drift while the flood is active; nodes die from battery
        depletion or random failure. Returns a metrics dict.

        routing: 'flood' (default) or 'fadcr'. None inherits the constructor
        mode. Phase 1: both modes currently forward by flooding; 'fadcr' only
        records the mode for metrics."""
        if routing is not None:
            if routing not in ("flood", "fadcr"):
                raise ValueError(f"routing must be 'flood' or 'fadcr', got {routing!r}")
            self.routing = routing
        self.flood_active_until_ms = report_interval_ms * int(cycles * flood_fraction)

        for cycle in range(cycles):
            self.cycle_count = cycle
            t0 = cycle * report_interval_ms

            # Random hardware failures at cycle start (battery death is dynamic).
            for node in self.nodes.values():
                if node.alive and node.role != ROLE_GATEWAY and self.rng.random() < self.failure_p_c:
                    node.alive = False
                    self.dead_nodes.append(node.node_id)
                    if verbose:
                        print(f"[{t0:8} ms] [FAILURE ] Node {node.node_id} failed.")

            # Drift buoys during the flood window.
            if t0 < self.flood_active_until_ms:
                interval_s = report_interval_ms / 1000.0
                for node in self.nodes.values():
                    node.apply_drift(FLOOD_CURRENT_MPS, interval_s, direction_deg=0.0)

            # Every alive node reports; gateways only relay.
            for node in self.nodes.values():
                if not node.alive or node.role == ROLE_GATEWAY:
                    continue
                # Sleep consumption between reports.
                node.consume(SLEEP_COST_MAH_PER_MIN * (report_interval_ms / 60000.0))
                if not node.alive:
                    continue
                alarm = (self.rng.random() < 0.05)  # occasional alarm frame
                water = self.rng.randint(100, 800)
                pkt = node.make_packet(water=water, battery_pct=0, alarm=alarm)
                if pkt is not None:
                    pkt.battery = self.battery_pct(node)
                    self.add_event(t0 + self.rng.randint(0, 400), "TX_START",
                                   {"node_id": node.node_id, "packet": pkt})

            # Run the event queue up to the next cycle boundary.
            horizon = (cycle + 1) * report_interval_ms
            while self.event_queue and self.event_queue[0][0] < horizon:
                self.current_time_ms, event_type, data = self.pop_next()
                if event_type == "TX_START":
                    self.handle_tx_start(data)
                elif event_type == "TX_DONE":
                    self.handle_tx_done(data)
                elif event_type == "RX_PACKET":
                    self.handle_rx_packet(data)

        # Drain any tail events (final cycle forwarding).
        while self.event_queue:
            self.current_time_ms, event_type, data = self.pop_next()
            if event_type == "TX_START":
                self.handle_tx_start(data)
            elif event_type == "TX_DONE":
                self.handle_tx_done(data)
            elif event_type == "RX_PACKET":
                self.handle_rx_packet(data)

        return self.compute_metrics(cycles)

    def battery_pct(self, node: SimNode) -> int:
        return int(max(0.0, min(100.0, node.energy_mah / NODE_BATTERY_MAH * 100.0)))

    def compute_metrics(self, cycles: int) -> Dict[str, Any]:
        origins = {nid for nid, n in self.nodes.items() if n.role != ROLE_GATEWAY}
        delivered = {}
        for rec in self.gateway_received:
            delivered[rec["origin"]] = delivered.get(rec["origin"], 0) + 1
        expected = {o: self.nodes[o].reports_sent for o in origins}
        return {
            "cycles": cycles,
            "collisions": self.collisions,
            "hop_drops": self.hop_drops,
            "dead_nodes": sorted(self.dead_nodes),
            "expected": expected,
            "delivered": delivered,
            "delivery_ratio": {
                o: (delivered.get(o, 0) / expected[o]) if expected[o] else 0.0
                for o in origins
            },
            "avg_hops": (sum(r["hops"] for r in self.gateway_received) /
                         len(self.gateway_received)) if self.gateway_received else 0.0,
            "final_battery_pct": {
                nid: self.battery_pct(n) for nid, n in self.nodes.items()
            },
            "routing": self.routing,
            "failovers": self.failovers,
            "flood_fallbacks": self.flood_fallbacks,
            "adv_count": self.adv_count,
        }

    # -- event handlers ------------------------------------------------------
    def handle_tx_start(self, data: Dict[str, Any]):
        node_id = data["node_id"]
        packet = data["packet"]
        node = self.nodes[node_id]
        if not node.alive:
            return

        # Energy gate: a dead battery cannot transmit.
        node.consume(TX_COST_MAH)
        if not node.alive:
            self.dead_nodes.append(node_id)
            print(f"[{self.current_time_ms:8} ms] [BATTERY ] Node {node_id} depleted during TX.")
            return

        node.is_transmitting = True
        node.tx_end_time = self.current_time_ms + LORA_TX_TIME_MS
        node.seen_cache.add((packet.origin, packet.seq))
        if packet.origin == node_id:
            node.reports_sent += 1  # only count the originator's own transmissions

        self.add_event(self.current_time_ms + LORA_TX_TIME_MS, "TX_DONE",
                       {"node_id": node_id, "packet": packet})

    def handle_tx_done(self, data: Dict[str, Any]):
        node_id = data["node_id"]
        node = self.nodes[node_id]
        node.is_transmitting = False

        # Propagate to all nodes in range (flooding; FADCR route selection is
        # layered on top by the sustained scenario's callers).
        packet = data["packet"]
        for target_id, target_node in self.nodes.items():
            if target_id == node_id or not target_node.alive:
                continue
            dist = node.distance_to(target_node)
            if self.rng.random() < self.calculate_p_drop(dist):
                continue  # lost in the channel
            copied = packet.copy()
            copied.sender = node_id
            self.add_event(self.current_time_ms, "RX_PACKET", {
                "rx_node_id": target_id, "tx_node_id": node_id,
                "packet": copied, "distance": dist})

    def handle_rx_packet(self, data: Dict[str, Any]):
        rx_node_id = data["rx_node_id"]
        tx_node_id = data["tx_node_id"]
        packet = data["packet"]
        rx_node = self.nodes[rx_node_id]
        if not rx_node.alive:
            return

        # Collision: receiver is itself transmitting and misses the frame.
        if rx_node.is_transmitting:
            self.collisions += 1
            return

        # Receiver consumes energy for the RX window.
        rx_node.consume(RX_COST_MAH)
        if not rx_node.alive:
            self.dead_nodes.append(rx_node_id)
            return

        # Deduplication check
        if (packet.origin, packet.seq) in rx_node.seen_cache:
            return
        rx_node.seen_cache.add((packet.origin, packet.seq))

        # Gateway captures the payload and stops (no re-flooding from sink).
        if rx_node.role == ROLE_GATEWAY:
            self.gateway_received.append({
                "origin": packet.origin, "time_ms": self.current_time_ms,
                "hops": packet.hops + 1, "packet": packet})
            return

        # Hop limit
        if packet.hops >= MAX_HOPS:
            self.hop_drops += 1
            return

        backoff = self.rng.randint(MIN_BACKOFF_MS, MAX_BACKOFF_MS)
        forwarded = packet.copy()
        forwarded.hops += 1
        self.add_event(self.current_time_ms + backoff, "TX_START",
                       {"node_id": rx_node_id, "packet": forwarded})

    # -- reporting -----------------------------------------------------------
    def print_topology(self):
        print("Network Topology Configured:")
        for node in self.nodes.values():
            role = "SINK GATEWAY" if node.role == ROLE_GATEWAY else node.role
            print(f" - Node {node.node_id:8} at ({node.x:6.1f}m, {node.y:6.1f}m) [{role}] "
                  f"battery {node.energy_mah:.0f} mAh")

    def print_link_analysis(self):
        print(f"\nLink Range Analysis (Nominal Range: {LORA_RANGE_M}m):")
        for name_a, node_a in self.nodes.items():
            neighbors = []
            for name_b, node_b in self.nodes.items():
                if name_a == name_b:
                    continue
                dist = node_a.distance_to(node_b)
                p_loss = self.calculate_p_drop(dist)
                if p_loss < 0.95:
                    neighbors.append(f"{name_b}({dist:.0f}m, loss:{p_loss * 100:.1f}%)")
            print(f" Node {name_a:7} can reach: {', '.join(neighbors)}")
        print("-" * 80)

    def print_summary(self):
        print("=" * 80)
        print(f"SIMULATION COMPLETED AT {self.current_time_ms} ms")
        print("=" * 80)
        if self.gateway_received:
            print("SUCCESS: Gateway received packet(s)!")
            for idx, item in enumerate(self.gateway_received):
                print(f" - Path {idx + 1}: Reached Gateway in {item['time_ms']:.1f} ms "
                      f"via Hop count: {item['hops']}")
                print(f"   Payload: {json_payload(item['packet'])}")
        else:
            print("FAILURE: Telemetry packet failed to reach the Gateway!")
        print(f"Collisions: {self.collisions} | Hop-limit drops: {self.hop_drops} | "
              f"Dead nodes: {len(self.dead_nodes)}")
        print("=" * 80)


def json_payload(packet: Packet) -> str:
    return json.dumps(packet.to_dict(), separators=(',', ':'))


def run_fadcr_demo() -> None:
    print(fadcr_demo())


def main(argv: Optional[List[str]] = None) -> None:
    parser = argparse.ArgumentParser(description="Off-Grid Swarm mesh digital twin")
    parser.add_argument("--scenario", choices=["flood", "sustained"], default="flood",
                        help="flood = one-shot alert demo (default); sustained = energy/drift/failure run")
    parser.add_argument("--cycles", type=int, default=288,
                        help="report cycles for the sustained scenario (288 = 1 day @ 5 min)")
    parser.add_argument("--seed", type=int, default=42, help="RNG seed for reproducibility")
    parser.add_argument("--routing", choices=["flood", "fadcr"], default="flood",
                        help="forwarding mode: flood (default) or fadcr (Phase 1: mode plumbing only)")
    parser.add_argument("--fadcr-demo", action="store_true", help="print the FADCR routing demo")
    args = parser.parse_args(argv)

    if args.fadcr_demo:
        run_fadcr_demo()
        return

    sim = MeshSimulator(seed=args.seed, routing=args.routing)
    if args.scenario == "flood":
        sim.run()
    else:
        metrics = sim.run_sustained(cycles=args.cycles)
        print("\n" + "=" * 80)
        print("SUSTAINED SCENARIO METRICS")
        print("=" * 80)
        print(f"Cycles: {metrics['cycles']} | Collisions: {metrics['collisions']} | "
              f"Hop drops: {metrics['hop_drops']} | Dead nodes: {metrics['dead_nodes']}")
        print("Delivery ratio per origin:")
        for origin, ratio in metrics["delivery_ratio"].items():
            print(f"  {origin:8}: {ratio * 100:5.1f}% "
                  f"({metrics['delivered'].get(origin, 0)}/{metrics['expected'][origin]})")
        print(f"Average hops to gateway: {metrics['avg_hops']:.2f}")
        print("Final battery %:", metrics["final_battery_pct"])


if __name__ == "__main__":
    main()
