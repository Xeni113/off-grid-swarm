"""FADCR — Flood-Adaptive Dynamic Cost Routing.

A lightweight, deterministic (seeded) routing engine for the Off-Grid Swarm
digital twin. It scores routes by expected transmission count (ETX), predicts
link degradation from EWMA link-quality history, maintains a bounded route
cache, and provides failover to the next-best route with flood fallback.

Design assumptions (mapped to MESH_PROTOCOL.md for the V1 binary protocol):

- Link cost is ETX = 1 / p_success, where p_success is an EWMA of packet
  delivery over the link (alpha = EWMA_ALPHA, default 0.2). ETX is saturated
  at ETX_MAX so a dead link costs a finite, very large value.
- A link is DEGRADED when predicted ETX crosses ETX_DEGRADED (default 3.0,
  i.e. p_success < ~0.33). Degradation prediction fits a linear trend over the
  last EWMA_HISTORY samples and extrapolates to the crossing time; a positive
  trend (link improving) yields no prediction.
- Route cost = sum of per-hop ETX + HOP_PENALTY * hops. Lower is better.
  Ties break by higher RSSI, then lower next-hop ID (MESH_PROTOCOL.md).
- Routes expire after ROUTE_VALIDITY_S (default 1800 s = 30 min), matching the
  V1 route expiry. Routers refresh on each ROUTE_ADV (10 min period).
- Failover picks the next-best cached route whose next hop is alive; with no
  viable route the caller falls back to flooding (bounded discovery). This is
  the gateway-selection rule for leaf nodes that only know one gateway.
- All randomness is injectable for reproducible tests. The engine itself is
  pure Python with no dependencies.
"""

from __future__ import annotations

import math
import random
from dataclasses import dataclass, field
from typing import Dict, List, Optional, Sequence

# ---------------------------------------------------------------------------
# Tunable parameters (documented defaults)
# ---------------------------------------------------------------------------
EWMA_ALPHA = 0.2              # link-quality EWMA smoothing factor
EWMA_HISTORY = 8              # samples kept for degradation trend fitting
ETX_MAX = 50.0                # saturation cost for a dead/unknown link
ETX_DEGRADED = 3.0            # ETX at/above which a link is "degraded"
HOP_PENALTY = 0.5             # per-hop cost added to route score
ROUTE_VALIDITY_S = 1800       # route cache validity (30 min, per MESH_PROTOCOL.md)
ROUTE_CACHE_MAX = 16          # max cached routes per node

# Normalized one-shot route-score weights used by tools/run_fadcr_sim.py.
FADCR_COST_WEIGHTS = {
    "link_quality": 0.45,
    "residual_energy": 0.20,
    "hop_count": 0.20,
    "alert_priority": 0.15,
}


def normalized_fadcr_cost(path, links, residual_energy, alert_priority,
                          max_hops=8):
    """Return a [0, 1] route cost from normalized radio, energy and urgency data.

    ``path`` is an ordered sequence of node IDs including source and gateway;
    ``links[(a, b)]`` is ``(RSSI dBm, SNR dB)`` for each directed hop.
    Battery values and alert priority are in [0, 1]. Higher priority gives
    fewer-hop routes more influence; lower cost is preferred.
    """
    if len(path) < 2:
        raise ValueError("A route must include at least one hop")
    if max_hops < 1 or len(path) - 1 > max_hops:
        raise ValueError("Route exceeds the configured maximum hop count")
    if not 0.0 <= alert_priority <= 1.0:
        raise ValueError("Alert priority must be normalized to [0, 1]")

    link_penalties = []
    for left, right in zip(path, path[1:]):
        if (left, right) not in links:
            raise ValueError(f"Missing radio metrics for hop {left!r}->{right!r}")
        rssi_dbm, snr_db = links[(left, right)]
        if not math.isfinite(rssi_dbm) or not math.isfinite(snr_db):
            raise ValueError("RSSI and SNR must be finite values")
        rssi_quality = min(1.0, max(0.0, (rssi_dbm + 120.0) / 80.0))
        snr_quality = min(1.0, max(0.0, (snr_db + 20.0) / 30.0))
        link_penalties.append(1.0 - (0.65 * rssi_quality + 0.35 * snr_quality))

    relay_nodes = path[1:-1]
    for node in relay_nodes:
        if node not in residual_energy or not 0.0 <= residual_energy[node] <= 1.0:
            raise ValueError(f"Residual battery fraction for relay {node!r} must be in [0, 1]")
    energy_penalty = (
        sum(1.0 - residual_energy[node] for node in relay_nodes) / len(relay_nodes)
        if relay_nodes else 0.0
    )
    hop_fraction = (len(path) - 1) / max_hops
    return (
        FADCR_COST_WEIGHTS["link_quality"] * sum(link_penalties) / len(link_penalties)
        + FADCR_COST_WEIGHTS["residual_energy"] * energy_penalty
        + FADCR_COST_WEIGHTS["hop_count"] * hop_fraction
        + FADCR_COST_WEIGHTS["alert_priority"] * alert_priority * hop_fraction
    )


@dataclass
class LinkQuality:
    """EWMA link-quality tracker with degradation prediction."""

    neighbor: str
    alpha: float = EWMA_ALPHA
    history: List[float] = field(default_factory=list)

    def __post_init__(self) -> None:
        self.p_success = 1.0  # optimistic start; first failures drop it fast

    def observe(self, success: bool) -> None:
        """Record one transmission outcome and update the EWMA estimate."""
        sample = 1.0 if success else 0.0
        self.p_success = (1.0 - self.alpha) * self.p_success + self.alpha * sample
        self.history.append(self.p_success)
        if len(self.history) > EWMA_HISTORY:
            self.history.pop(0)

    def etx(self) -> float:
        """Expected transmissions to deliver one packet over this link."""
        p = max(self.p_success, 1.0 / ETX_MAX)  # floor so ETX <= ETX_MAX
        return 1.0 / p

    def is_degraded(self) -> bool:
        return self.etx() >= ETX_DEGRADED

    def predict_degradation_s(self, now_s: float) -> Optional[float]:
        """Seconds until predicted ETX crosses ETX_DEGRADED, or None.

        Fits a least-squares trend to the EWMA history (in ETX space) and
        extrapolates. Returns None when the trend is improving or history is
        too short to extrapolate reliably.
        """
        if len(self.history) < 3:
            return None
        n = len(self.history)
        xs = list(range(n))
        ys = [1.0 / max(h, 1.0 / ETX_MAX) for h in self.history]  # ETX series
        mean_x = sum(xs) / n
        mean_y = sum(ys) / n
        num = sum((xs[i] - mean_x) * (ys[i] - mean_y) for i in range(n))
        den = sum((xs[i] - mean_x) ** 2 for i in range(n))
        if abs(den) < 1e-9:
            return None
        slope = num / den  # ETX-space slope; positive = degrading
        current_etx = ys[-1]
        if current_etx >= ETX_DEGRADED:
            return 0.0
        if slope <= 0:  # ETX falling = link improving: no failure prediction
            return None
        # Solve current + slope * k == ETX_DEGRADED
        k = (ETX_DEGRADED - current_etx) / slope
        if k < 0:
            return None
        # k is in EWMA-sample steps; each step is one observe() apart.
        # Caller provides an estimate of seconds per sample via SAMPLE_INTERVAL_S.
        return k * SAMPLE_INTERVAL_S

    def __repr__(self) -> str:  # pragma: no cover - debug aid
        return f"LinkQuality({self.neighbor}, p={self.p_success:.3f}, etx={self.etx():.2f})"


# Seconds per observe() sample; used by predict_degradation_s. The digital twin
# calls observe() once per routing opportunity, so this is the link's nominal
# update cadence (report period for a leaf, rendezvous for a router).
SAMPLE_INTERVAL_S = 300.0


@dataclass
class Route:
    """A cached route to a gateway."""

    gateway: str
    next_hop: str
    cost: float
    learned_s: float
    validity_s: float = ROUTE_VALIDITY_S
    rssi_dbm: float = -120.0
    snr_db: float = 0.0
    hop_count: int = 1

    def expired(self, now_s: float) -> bool:
        return (now_s - self.learned_s) > self.validity_s


class FadcrRouter:
    """Per-node routing state: link qualities, route cache, selection/failover."""

    def __init__(self, node_id: str, rng: Optional[random.Random] = None) -> None:
        self.node_id = node_id
        self.links: Dict[str, LinkQuality] = {}
        self.routes: Dict[str, List[Route]] = {}  # gateway -> sorted route list
        self.rng = rng if rng is not None else random.Random()

    # -- link layer ---------------------------------------------------------
    def link(self, neighbor: str) -> LinkQuality:
        if neighbor not in self.links:
            self.links[neighbor] = LinkQuality(neighbor)
        return self.links[neighbor]

    def observe_link(self, neighbor: str, success: bool) -> None:
        self.link(neighbor).observe(success)

    def link_etx(self, neighbor: str) -> float:
        if neighbor not in self.links:
            return ETX_MAX
        return self.links[neighbor].etx()

    def predict_link_degradation_s(self, neighbor: str, now_s: float) -> Optional[float]:
        if neighbor not in self.links:
            return None
        return self.links[neighbor].predict_degradation_s(now_s)

    # -- route learning -----------------------------------------------------
    def learn_route(self, gateway: str, next_hop: str, link_etx: float,
                    now_s: float, validity_s: float = ROUTE_VALIDITY_S,
                    rssi_dbm: float = -120.0, snr_db: float = 0.0,
                    hop_count: int = 1) -> None:
        """Add or refresh a route. Local cost = link ETX + hop penalty.

        The caller passes the *accumulated* cost from the advertisement plus
        this node's own local link cost (per MESH_PROTOCOL.md routing rules).
        """
        cost = link_etx + HOP_PENALTY * hop_count
        routes = self.routes.setdefault(gateway, [])
        # Refresh existing entry for the same next hop rather than duplicating.
        for r in routes:
            if r.next_hop == next_hop:
                r.cost = cost
                r.learned_s = now_s
                r.rssi_dbm = rssi_dbm
                r.snr_db = snr_db
                r.hop_count = hop_count
                self._sort(gateway)
                return
        routes.append(Route(gateway, next_hop, cost, now_s, validity_s,
                            rssi_dbm, snr_db, hop_count))
        self._sort(gateway)
        if len(routes) > ROUTE_CACHE_MAX:
            routes.pop()  # keep the sorted list bounded

    def _sort(self, gateway: str) -> None:
        self.routes[gateway].sort(key=lambda r: (r.cost, -r.rssi_dbm, r.next_hop))

    # -- selection / failover ----------------------------------------------
    def select_route(self, gateway: str, now_s: float,
                     alive: Sequence[str]) -> Optional[Route]:
        """Best non-expired route whose next hop is alive."""
        routes = self.routes.get(gateway, [])
        for r in routes:
            if r.expired(now_s):
                continue
            if r.next_hop in alive:
                return r
        return None

    def failover(self, gateway: str, now_s: float, alive: Sequence[str],
                 current_hop: Optional[str] = None) -> Optional[Route]:
        """Next-best route after the primary fails, else None (flood fallback)."""
        routes = self.routes.get(gateway, [])
        for r in routes:
            if r.expired(now_s):
                continue
            if r.next_hop in alive and r.next_hop != current_hop:
                return r
        return None

    def expire_routes(self, now_s: float) -> int:
        removed = 0
        for gateway in list(self.routes):
            before = len(self.routes[gateway])
            self.routes[gateway] = [r for r in self.routes[gateway] if not r.expired(now_s)]
            removed += before - len(self.routes[gateway])
        return removed

    # -- stats --------------------------------------------------------------
    def summary(self) -> Dict[str, object]:
        return {
            "node": self.node_id,
            "links": {k: round(v.etx(), 2) for k, v in self.links.items()},
            "routes": {
                gw: [(r.next_hop, round(r.cost, 2), r.hop_count) for r in rs]
                for gw, rs in self.routes.items()
            },
        }


def demo() -> str:
    """Runnable FADCR demonstration used by --fadcr-demo."""
    rng = random.Random(7)
    router = FadcrRouter("BB02", rng)

    lines = []
    lines.append("FADCR demo: router BB02 learns two paths to GATEWAY.")
    lines.append("Hop 1: BB02 -> BB03 (good), Hop 2: BB02 -> BB04 (lossy)")

    # Observe link outcomes first so costs reflect real link quality.
    for _ in range(6):
        router.observe_link("BB03", success=True)
    for _ in range(6):
        router.observe_link("BB04", success=rng.random() > 0.6)

    # Learn both paths from ROUTE_ADVs (advertised cost + local link ETX).
    router.learn_route("GATEWAY", "BB03", router.link_etx("BB03"), 0.0, rssi_dbm=-75.0)
    router.learn_route("GATEWAY", "BB04", router.link_etx("BB04"), 0.0, rssi_dbm=-95.0)

    selected = router.select_route("GATEWAY", 0.0, alive=["BB03", "BB04"])
    lines.append(f"Selected route: {selected.next_hop} (cost {selected.cost:.2f})")

    # BB03 dies -> failover to BB04.
    backup = router.failover("GATEWAY", 0.0, alive=["BB04"], current_hop="BB03")
    lines.append(f"BB03 dead -> failover: {backup.next_hop} (cost {backup.cost:.2f})")

    pred = router.predict_link_degradation_s("BB04", 0.0)
    lines.append(f"BB04 degradation prediction: {'in ' + str(round(pred)) + ' s' if pred is not None else 'not degrading'}")
    return "\n".join(lines)


if __name__ == "__main__":
    print(demo())
