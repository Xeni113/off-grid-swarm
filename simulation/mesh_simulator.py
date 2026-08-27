import argparse
import json
import math
import random
import time
from typing import Dict, List, Optional, Tuple, Any

from fadcr import FadcrRouter, demo as fadcr_demo
from link_adaptation import (LinkAdaptationEngine, LinkMetrics,
                             Mode as AdapMode, airtime_ms)

# ==============================================================================
# Simulation Configurations
# ==============================================================================
LORA_RANGE_M = 800.0        # Transmission range with 100% reliability (diminishing after)
LORA_TX_TIME_MS = 120       # Time on-air for a LoRa telemetry packet
MIN_BACKOFF_MS = 100        # Minimum CSMA backoff
MAX_BACKOFF_MS = 500        # Maximum CSMA backoff
MAX_HOPS = 5                # Hop routing limit

# FADCR routing (Phase 3: mode option + gateway ADV origination + route
# learning + route-aware data forwarding with failover and flood fallback,
# per docs/FADCR_FORWARDING_INTEGRATION_PLAN.md)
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
                 next_hop: Optional[str] = None, is_adv: bool = False,
                 adv_cost: float = 0.0):
        self.origin = origin
        self.sender = sender
        self.seq = seq
        self.hops = hops
        self.water = water
        self.battery = battery
        self.alarm = alarm
        self.next_hop = next_hop      # intended forwarder; None = broadcast/flood
        self.is_adv = is_adv          # True = FADCR route advertisement frame
        self.adv_cost = adv_cost      # accumulated route cost (ADV frames only)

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
        if self.is_adv:
            d["adv_cost"] = round(self.adv_cost, 3)
        return d

    def copy(self):
        p = Packet(self.origin, self.sender, self.seq, self.hops,
                   self.water, self.battery, self.alarm)
        p.next_hop = self.next_hop
        p.is_adv = self.is_adv
        p.adv_cost = self.adv_cost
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
        # Link adaptation (simulation/link_adaptation.py): per-node radio
        # operating point + engine state. Starts at the firmware defaults
        # (SF9, +20 dBm). The twin's channel model (calculate_p_drop) is
        # distance-only and deliberately unchanged: adaptation here drives the
        # DECISION mechanism and airtime accounting; the RF benefit of a
        # higher SF is a bench/field item (see docs/LINK_ADAPTATION_REPORT.md).
        self.sf = 9
        self.tx_power_dbm = 20
        self.adapt = LinkAdaptationEngine()
        self.link_retries = {}   # per-link failure tally (feeds the retry metric)
        self.airtime_total_ms = 0.0
        self.sf_tx_count = {7: 0, 9: 0, 12: 0}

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
                 routing: str = "flood", adaptive_link: bool = True):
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
        # FADCR forwarding mode. Phase 3: "fadcr" originates ROUTE_ADVs,
        # learns routes, and forwards data via directed next hops (one
        # forwarder per packet), failing over and flooding only as fallback.
        self.routing = routing
        self.adaptive_link = adaptive_link
        self.failovers = 0
        self.flood_fallbacks = 0
        self.adv_count = 0          # ADV frames transmitted (originated + rebroadcast)
        self.data_tx_count = 0      # data frames transmitted (both modes)
        self.total_airtime_ms = 0.0  # model-computed airtime (Semtech formula)
        self.sf_tx_count = {7: 0, 9: 0, 12: 0}
        self.adaptation_changes = 0
        self._gateway_ids = [nid for nid, n in self.nodes.items()
                             if n.role == ROLE_GATEWAY]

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
        mode. Phase 3: flood mode is unchanged (broadcast re-forwarding);
        'fadcr' additionally originates gateway ROUTE_ADVs, learns routes,
        forwards data via directed next hops, fails over to the next-best
        route, and falls back to flooding when no route exists."""
        if routing is not None:
            if routing not in ("flood", "fadcr"):
                raise ValueError(f"routing must be 'flood' or 'fadcr', got {routing!r}")
            self.routing = routing
        self.flood_active_until_ms = report_interval_ms * int(cycles * flood_fraction)

        # FADCR Phase 2: gateways originate a ROUTE_ADV at t=0 and every
        # ROUTE_ADV_PERIOD_MS thereafter; routers learn routes and rebroadcast
        # via handle_route_adv. Flood mode schedules nothing (unchanged).
        if self.routing == "fadcr":
            self.schedule_route_advs(cycles, report_interval_ms)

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

    # -- FADCR Phase 2: route advertisements ---------------------------------
    def schedule_route_advs(self, cycles: int, report_interval_ms: int) -> None:
        """FADCR: gateways originate a ROUTE_ADV at t=0 and every
        ROUTE_ADV_PERIOD_MS (MESH_PROTOCOL §3). ADVs propagate by broadcast;
        routers learn routes and rebroadcast in handle_route_adv. Data
        forwarding is NOT route-aware yet (Phase 3+).
        """
        horizon = cycles * report_interval_ms
        for gw_node in (n for n in self.nodes.values() if n.role == ROLE_GATEWAY):
            t = 0
            while t < horizon:
                adv = Packet(gw_node.node_id, gw_node.node_id, gw_node.adv_seq,
                             0, 0, 0, is_adv=True, adv_cost=0.0)
                gw_node.adv_seq += 1
                self.add_event(t, "TX_START",
                               {"node_id": gw_node.node_id, "packet": adv})
                t += ROUTE_ADV_PERIOD_MS

    def handle_route_adv(self, rx_node: SimNode, packet: Packet) -> None:
        """FADCR Phase 2: learn a route from an advertisement and rebroadcast
        it once (jittered backoff, hop budget ROUTE_ADV_MAX_HOPS, dedup by
        (origin, adv_seq)). Route learning happens on every copy so multiple
        paths are learned; rebroadcast is one per advertisement origination.

        ADV cost accumulation (per MESH_PROTOCOL §3 / fadcr.py learn_route):
        local_cost = advertised accumulated cost + this node's link ETX to the
        sender; the accumulated cost travels with the rebroadcast.
        """
        if rx_node.role == ROLE_GATEWAY:
            return  # sinks never learn routes or re-advertise
        sender = packet.sender
        # Passive link-quality data: an ADV copy that survived the channel is
        # a successful observation of the sender's link (FADCR Phase 3).
        rx_node.router.observe_link(sender, True)
        # link() creates the LinkQuality optimistically (p_success=1.0 -> ETX
        # 1.0) for a first-seen neighbor, per the plan's cold-start mitigation.
        local_cost = packet.adv_cost + rx_node.router.link(sender).etx()
        rx_node.router.learn_route(
            gateway=packet.origin,
            next_hop=sender,
            link_etx=local_cost,
            now_s=self.current_time_ms / 1000.0,
            hop_count=packet.hops + 1)

        # Rebroadcast each advertisement origination at most once (loop guard).
        key = (packet.origin, packet.seq)
        if key in rx_node.seen_cache:
            return
        rx_node.seen_cache.add(key)
        if packet.hops >= ROUTE_ADV_MAX_HOPS:
            return

        backoff = self.rng.randint(MIN_BACKOFF_MS, MAX_BACKOFF_MS)
        adv = packet.copy()
        adv.sender = rx_node.node_id
        adv.hops += 1
        adv.adv_cost = local_cost
        self.add_event(self.current_time_ms + backoff, "TX_START",
                       {"node_id": rx_node.node_id, "packet": adv})

    # -- FADCR Phase 3: route-aware forwarding + failover --------------------
    def choose_next_hop(self, node: SimNode) -> str:
        """FADCR: best learned route toward the gateway; FLOOD_TAG if none.

        select_route already skips expired routes and routes whose next hop is
        dead, so a stale primary naturally fails over to the next-best entry
        at selection time. Returns FLOOD_TAG (counted as a flood fallback)
        when no viable route exists.
        """
        if not self._gateway_ids:
            return FLOOD_TAG
        gateway = self._gateway_ids[0]
        now_s = self.current_time_ms / 1000.0
        alive = [nid for nid, n in self.nodes.items() if n.alive]
        route = node.router.select_route(gateway, now_s, alive)
        if route is not None:
            return route.next_hop
        self.flood_fallbacks += 1
        return FLOOD_TAG

    def _failover_retry(self, node: SimNode, packet: Packet, failed_hop: str) -> None:
        """FADCR: retry a failed directed transmission once.

        Called from handle_tx_done when the intended next hop missed the frame
        (distance loss). Chooses the next-best cached route excluding the
        failed hop; with no backup, falls back to flooding (FLOOD_TAG). The
        retry carries is_retry=True so handle_tx_start keeps its fixed next
        hop, and handle_tx_done will not retry the retry (one retry per hop).
        """
        if not self._gateway_ids:
            return
        gateway = self._gateway_ids[0]
        now_s = self.current_time_ms / 1000.0
        alive = [nid for nid, n in self.nodes.items() if n.alive]
        backup = node.router.failover(gateway, now_s, alive, current_hop=failed_hop)
        retry = packet.copy()
        if backup is not None:
            self.failovers += 1
            retry.next_hop = backup.next_hop
        else:
            self.flood_fallbacks += 1
            retry.next_hop = FLOOD_TAG
        self.add_event(self.current_time_ms + self.rng.randint(MIN_BACKOFF_MS, MAX_BACKOFF_MS),
                       "TX_START", {"node_id": node.node_id, "packet": retry,
                                     "is_retry": True})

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
            "data_tx_count": self.data_tx_count,
            "adaptive_link": self.adaptive_link,
            "total_airtime_ms": round(self.total_airtime_ms, 3),
            "sf_tx_count": self.sf_tx_count,
            "adaptation_changes": self.adaptation_changes,
            "routes_learned": {
                nid: sum(len(rs) for rs in node.router.routes.values())
                for nid, node in self.nodes.items()
            },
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

        # FADCR Phase 3: every data frame gets a next hop (or the flood tag).
        # Failover retries carry a fixed next hop (is_retry=True) and skip
        # re-selection; FLOOD_TAG frames keep flood semantics (they are the
        # explicit fallback and stay broadcast); ADVs are inherently broadcast.
        if (self.routing == "fadcr" and not packet.is_adv
                and packet.next_hop != FLOOD_TAG
                and not data.get("is_retry", False)):
            packet.next_hop = self.choose_next_hop(node)

        # Link adaptation (directed data frames only). Broadcast frames and
        # ADVs have no target link, so they keep the current operating point.
        # The twin feeds the engine its OWN metrics: ETX + observation count
        # from the FADCR router and the per-link retry tally (no RF model =>
        # rssi/snr stay at the unknown defaults). The twin's channel model
        # (calculate_p_drop) is distance-only and UNCHANGED, so adaptation
        # does not alter delivery here; it drives the decision mechanism and
        # the airtime/energy accounting (docs/LINK_ADAPTATION_REPORT.md).
        directed = (self.routing == "fadcr" and not packet.is_adv
                    and packet.next_hop not in (FLOOD_TAG, None))
        if self.adaptive_link and directed:
            nh = packet.next_hop
            lq = node.router.link(nh)
            # Honest metric feed: the twin has no RF model, so RSSI/SNR stay
            # at the unknown defaults. Only metrics the sim actually tracks
            # are fed: FADCR ETX + observation count, and the per-link retry
            # tally (docs/LINK_ADAPTATION_REPORT.md section 4).
            m = LinkMetrics(etx=lq.etx(),
                            retries=node.link_retries.get(nh, 0),
                            samples=len(lq.history))
            if node.adapt.evaluate(m, int(self.current_time_ms)):
                self.adaptation_changes += 1
            node.sf = node.adapt.sf
            node.tx_power_dbm = node.adapt.power
        # Airtime accounting + SF histogram for every directed TX (when
        # adaptation is off the SF stays at the baseline 9, so the off-run is
        # the SF9 baseline).
        if directed:
            air = airtime_ms(len(json_payload(packet).encode()), node.sf)
            node.airtime_total_ms += air
            self.total_airtime_ms += air
            node.sf_tx_count[node.sf] = node.sf_tx_count.get(node.sf, 0) + 1
            self.sf_tx_count[node.sf] = self.sf_tx_count.get(node.sf, 0) + 1

        node.is_transmitting = True
        node.tx_end_time = self.current_time_ms + LORA_TX_TIME_MS
        node.seen_cache.add((packet.origin, packet.seq))
        if packet.origin == node_id and not packet.is_adv:
            node.reports_sent += 1  # only count the originator's own data reports
        if packet.is_adv:
            self.adv_count += 1     # count every ADV frame put on air
        else:
            self.data_tx_count += 1

        self.add_event(self.current_time_ms + LORA_TX_TIME_MS, "TX_DONE",
                       {"node_id": node_id, "packet": packet,
                        "is_retry": data.get("is_retry", False)})

    def handle_tx_done(self, data: Dict[str, Any]):
        node_id = data["node_id"]
        node = self.nodes[node_id]
        node.is_transmitting = False
        packet = data["packet"]

        # FADCR Phase 3: a directed data frame names its intended next hop.
        intended = None
        if self.routing == "fadcr" and not packet.is_adv and packet.next_hop != FLOOD_TAG:
            intended = packet.next_hop

        # Physical broadcast propagation (identical for both modes): distance
        # loss is decided here; collision loss is decided at RX time.
        scheduled_intended = False
        for target_id, target_node in self.nodes.items():
            if target_id == node_id or not target_node.alive:
                continue
            dist = node.distance_to(target_node)
            if self.rng.random() < self.calculate_p_drop(dist):
                continue  # lost in the channel
            if intended is not None and target_id == intended:
                scheduled_intended = True
            copied = packet.copy()
            copied.sender = node_id
            self.add_event(self.current_time_ms, "RX_PACKET", {
                "rx_node_id": target_id, "tx_node_id": node_id,
                "packet": copied, "distance": dist})

        # FADCR Phase 3: the intended hop missed the frame on distance loss.
        # Observe the failed link (feeds ETX) and retry once via failover; with
        # no backup route, fall back to flooding. Collision-induced losses are
        # observed at RX time (see handle_rx_packet) and do not trigger a
        # retry (Phase-3 simplification).
        if intended is not None:
            if not scheduled_intended:
                node.router.observe_link(intended, False)
                node.link_retries[intended] = node.link_retries.get(intended, 0) + 1
                if not data.get("is_retry", False):
                    self._failover_retry(node, packet, intended)

    def handle_rx_packet(self, data: Dict[str, Any]):
        rx_node_id = data["rx_node_id"]
        tx_node_id = data["tx_node_id"]
        packet = data["packet"]
        rx_node = self.nodes[rx_node_id]
        if not rx_node.alive:
            return

        # Collision: receiver is itself transmitting and misses the frame. For
        # FADCR, a collision on the intended hop is a failed delivery outcome
        # that feeds the sender's ETX for that link.
        if rx_node.is_transmitting:
            self.collisions += 1
            if (self.routing == "fadcr" and not packet.is_adv
                    and packet.next_hop == rx_node_id):
                self.nodes[tx_node_id].router.observe_link(rx_node_id, False)
                txn = self.nodes[tx_node_id]
                txn.link_retries[rx_node_id] = txn.link_retries.get(rx_node_id, 0) + 1
            return

        # Receiver consumes energy for the RX window.
        rx_node.consume(RX_COST_MAH)
        if not rx_node.alive:
            self.dead_nodes.append(rx_node_id)
            return

        # FADCR Phase 2: route advertisements are handled by the ADV path
        # (route learning + jittered rebroadcast) instead of data forwarding.
        if packet.is_adv:
            self.handle_route_adv(rx_node, packet)
            return

        # FADCR Phase 3: directed routing — accept only when addressed to us,
        # or when the frame is an explicit flood (FLOOD_TAG / None). Everyone
        # else drops silently, before dedup, so a later failover retry to this
        # node is not suppressed by a copy it only overheard.
        if self.routing == "fadcr" and packet.next_hop not in (rx_node_id, FLOOD_TAG, None):
            return

        # Deduplication check
        if (packet.origin, packet.seq) in rx_node.seen_cache:
            return
        rx_node.seen_cache.add((packet.origin, packet.seq))

        # FADCR Phase 3: an accepted copy is a successful delivery to the
        # intended hop (feeds the sender's ETX for that link).
        if self.routing == "fadcr" and not packet.is_adv and packet.next_hop == rx_node_id:
            self.nodes[tx_node_id].router.observe_link(rx_node_id, True)
            self.nodes[tx_node_id].link_retries[rx_node_id] = 0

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
                        help="forwarding mode: flood (default) or fadcr (route-aware forwarding + failover)")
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
