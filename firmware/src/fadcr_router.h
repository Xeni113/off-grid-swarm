#ifndef FADCR_ROUTER_H
#define FADCR_ROUTER_H

// FADCR — Flood-Adaptive Dynamic Cost Routing, firmware port.
//
// SOURCE OF TRUTH: simulation/fadcr.py (the repository's FADCR engine).
// This file is a faithful C++ port of that module for the ESP32 firmware:
// the same EWMA link-quality model, the same ETX cost, the same degradation
// prediction (least-squares in ETX space), the same route cache with the
// same sort key (cost, then higher RSSI, then lexicographic next-hop), the
// same expiry and failover rules, and the same bounded route cache
// (ROUTE_CACHE_MAX per gateway, exactly like the simulator).
//
// Parity is enforced by tests/fadcr_parity/: the simulator generates the
// expected decisions for deterministic scenarios; the native test suite
// replays the identical inputs against this router and must reproduce them.
// See docs/FADCR_TRACEABILITY.md for the function-by-function mapping and
// docs/FADCR_FIRMWARE_REPORT.md for the measured performance/memory data.
//
// Documented divergences (all firmware-side knowledge-horizon or
// embedded-memory constraints; the decision math is unchanged):
//  - The simulator keeps unbounded dicts. The firmware uses FIXED arrays
//    (no heap in the routing path): MAX_NEIGHBORS link records and
//    MAX_GATEWAYS route buckets of ROUTE_CACHE_MAX routes each. When a
//    table is full the oldest entry is evicted; the simulator never evicts
//    (its tables never fill in the twin's node counts).
//  - The simulator is told who is "alive" with global omniscience. The
//    firmware infers aliveness from last-heard time: a neighbor is alive
//    if heard within NEIGHBOR_ALIVE_MS (== route validity). This is the
//    knowledge horizon of a real node, not a math change.
//  - Time is expressed in milliseconds (firmware convention); the sim uses
//    seconds. All conversions are exact (validity and expiry compare
//    (now - learned) > validity in the same units on both sides).
//
// No external dependencies: pure C++11, std::string-free fixed buffers in
// the data path (std::vector/std::string appear only in the alive-list and
// summary APIs used by callers/tests, not in route storage).

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace fadcr {

// ---------------------------------------------------------------------------
// Tunable parameters — byte-for-byte from simulation/fadcr.py (lines 37-43).
// ---------------------------------------------------------------------------
constexpr double  EWMA_ALPHA        = 0.2;    // link-quality EWMA smoothing
constexpr int     EWMA_HISTORY      = 8;      // samples kept for trend fitting
constexpr double  ETX_MAX           = 50.0;   // saturation cost, dead/unknown link
constexpr double  ETX_DEGRADED      = 3.0;    // ETX at/above which a link is degraded
constexpr double  HOP_PENALTY       = 0.5;    // per-hop cost added to route score
constexpr uint32_t ROUTE_VALIDITY_MS = 1800000u; // 1800 s route validity (MESH_PROTOCOL.md)
constexpr int     ROUTE_CACHE_MAX   = 16;     // max cached routes per gateway (sim)
constexpr double  SAMPLE_INTERVAL_S = 300.0;  // seconds per observe() sample (sim)

// Firmware-side bounds (embedded memory; see divergences above).
constexpr size_t  MAX_NEIGHBORS     = 16;
constexpr size_t  MAX_GATEWAYS      = 4;
constexpr size_t  MAX_NODE_ID       = 12;     // longest id in use: "GATEWAY", "NATIVE000001"
constexpr uint32_t NEIGHBOR_ALIVE_MS = ROUTE_VALIDITY_MS; // silence >= validity => presumed dead

// ---------------------------------------------------------------------------
// LinkQuality — EWMA tracker with degradation prediction (fadcr.py lines
// 47-107). p_success, history, etx(), is_degraded(), predict_degradation_s()
// are transcribed 1:1; the only difference is a ring buffer instead of a
// Python list (identical contents).
// ---------------------------------------------------------------------------
class LinkQuality {
public:
    char neighbor[MAX_NODE_ID + 1] = {0};
    double p_success = 1.0;                    // optimistic start (sim __post_init__)
    double history[EWMA_HISTORY] = {0};        // ring of EWMA p_success samples
    int historyLen = 0;
    uint32_t lastHeardMs = 0;                  // firmware aliveness (not in sim)

    void observe(bool success) {
        const double sample = success ? 1.0 : 0.0;
        p_success = (1.0 - EWMA_ALPHA) * p_success + EWMA_ALPHA * sample;
        if (historyLen < EWMA_HISTORY) {
            history[historyLen++] = p_success;
        } else {
            for (int i = 0; i < EWMA_HISTORY - 1; ++i) history[i] = history[i + 1];
            history[EWMA_HISTORY - 1] = p_success;
        }
    }

    // ETX = 1 / p_success, floored so ETX <= ETX_MAX (sim lines 63-68).
    double etx() const {
        const double floor = 1.0 / ETX_MAX;
        const double p = (p_success > floor) ? p_success : floor;
        return 1.0 / p;
    }

    bool isDegraded() const { return etx() >= ETX_DEGRADED; }

    // Least-squares trend in ETX space, extrapolated to the ETX_DEGRADED
    // crossing (sim lines 73-104). Returns false = no prediction (None in
    // the sim); true with outSeconds = 0.0 when already degraded.
    bool predictDegradationS(double& outSeconds) const {
        if (historyLen < 3) return false;
        const int n = historyLen;
        const double floor = 1.0 / ETX_MAX;
        double sumY = 0.0;
        for (int i = 0; i < n; ++i) {
            const double h = (history[i] > floor) ? history[i] : floor;
            sumY += 1.0 / h;
        }
        const double meanX = (double)(n - 1) / 2.0;
        const double meanY = sumY / (double)n;
        double num = 0.0, den = 0.0;
        for (int i = 0; i < n; ++i) {
            const double h = (history[i] > floor) ? history[i] : floor;
            const double y = 1.0 / h;
            const double dx = (double)i - meanX;
            num += dx * (y - meanY);
            den += dx * dx;
        }
        if (den > -1e-9 && den < 1e-9) return false;
        const double slope = num / den;
        const double current = 1.0 / ((history[n - 1] > floor) ? history[n - 1] : floor);
        if (current >= ETX_DEGRADED) { outSeconds = 0.0; return true; }
        if (slope <= 0.0) return false;        // improving link: no prediction
        const double k = (ETX_DEGRADED - current) / slope;
        if (k < 0.0) return false;
        outSeconds = k * SAMPLE_INTERVAL_S;
        return true;
    }
};

// ---------------------------------------------------------------------------
// Route — cached route to a gateway (fadcr.py lines 112-130).
// ---------------------------------------------------------------------------
struct Route {
    char gateway[MAX_NODE_ID + 1] = {0};
    char nextHop[MAX_NODE_ID + 1] = {0};
    double cost = 0.0;
    uint32_t learnedMs = 0;
    uint32_t validityMs = ROUTE_VALIDITY_MS;
    double rssiDbm = -120.0;
    double snrDb = 0.0;
    uint8_t hopCount = 1;

    bool expired(uint32_t nowMs) const {
        return (nowMs - learnedMs) > validityMs;
    }
};

// ---------------------------------------------------------------------------
// FadcrRouter — per-node routing state (fadcr.py lines 132-231).
// ---------------------------------------------------------------------------
class FadcrRouter {
public:
    // -- link layer ---------------------------------------------------------
    // nowMs is explicit (millis() at the caller) so the router is pure and
    // tests can replay scenarios at exact times.
    void observeLink(const char* neighbor, bool success, uint32_t nowMs) {
        LinkQuality* lq = findOrCreateLink(neighbor);
        lq->observe(success);
        lq->lastHeardMs = nowMs;
    }

    double linkEtx(const char* neighbor) const {
        const LinkQuality* lq = findLink(neighbor);
        return (lq != nullptr) ? lq->etx() : ETX_MAX;   // unknown link => ETX_MAX (sim)
    }

    bool predictLinkDegradationS(const char* neighbor, double& outSeconds) const {
        const LinkQuality* lq = findLink(neighbor);
        return (lq != nullptr) && lq->predictDegradationS(outSeconds);
    }

    // -- route learning -----------------------------------------------------
    void learnRoute(const char* gateway, const char* nextHop, double linkEtx,
                    uint32_t nowMs, double validityMs = (double)ROUTE_VALIDITY_MS,
                    double rssiDbm = -120.0, double snrDb = 0.0,
                    uint8_t hopCount = 1) {
        // cost = link_etx + HOP_PENALTY * hop_count (sim learn_route line 170).
        const double cost = linkEtx + HOP_PENALTY * (double)hopCount;
        GatewayBucket* bucket = findOrCreateBucket(gateway);
        for (int i = 0; i < bucket->count; ++i) {
            if (std::strcmp(bucket->routes[i].nextHop, nextHop) == 0) {
                Route& r = bucket->routes[i];
                r.cost = cost;
                r.learnedMs = nowMs;
                r.rssiDbm = rssiDbm;
                r.snrDb = snrDb;
                r.hopCount = hopCount;
                sortBucket(bucket);
                return;
            }
        }
        if (bucket->count < ROUTE_CACHE_MAX) {
            Route& r = bucket->routes[bucket->count++];
            std::strncpy(r.gateway, gateway, MAX_NODE_ID);
            std::strncpy(r.nextHop, nextHop, MAX_NODE_ID);
            r.cost = cost;
            r.learnedMs = nowMs;
            r.validityMs = (uint32_t)validityMs;
            r.rssiDbm = rssiDbm;
            r.snrDb = snrDb;
            r.hopCount = hopCount;
        }
        sortBucket(bucket);
        // Bounded cache: drop the worst (last after sort), exactly like the
        // simulator's `if len(routes) > ROUTE_CACHE_MAX: routes.pop()`.
        if (bucket->count > ROUTE_CACHE_MAX) bucket->count = ROUTE_CACHE_MAX;
    }

    // -- selection / failover ----------------------------------------------
    // Best non-expired route whose next hop is alive (sim select_route).
    bool selectRoute(const char* gateway, uint32_t nowMs,
                     const std::vector<std::string>& alive, Route& out) const {
        const GatewayBucket* bucket = findBucket(gateway);
        if (bucket == nullptr) return false;
        for (int i = 0; i < bucket->count; ++i) {
            const Route& r = bucket->routes[i];
            if (r.expired(nowMs)) continue;
            if (isAlive(r.nextHop, alive)) { out = r; return true; }
        }
        return false;
    }

    // Next-best non-expired route whose next hop is alive and differs from
    // currentHop; false = caller falls back to flooding (sim failover).
    bool failover(const char* gateway, uint32_t nowMs,
                  const std::vector<std::string>& alive, const char* currentHop,
                  Route& out) const {
        const GatewayBucket* bucket = findBucket(gateway);
        if (bucket == nullptr) return false;
        for (int i = 0; i < bucket->count; ++i) {
            const Route& r = bucket->routes[i];
            if (r.expired(nowMs)) continue;
            if (std::strcmp(r.nextHop, currentHop) == 0) continue;
            if (isAlive(r.nextHop, alive)) { out = r; return true; }
        }
        return false;
    }

    uint32_t expireRoutes(uint32_t nowMs) {
        uint32_t removed = 0;
        for (int b = 0; b < _bucketCount; ++b) {
            GatewayBucket& bucket = _buckets[b];
            int keep = 0;
            for (int i = 0; i < bucket.count; ++i) {
                if (bucket.routes[i].expired(nowMs)) { ++removed; continue; }
                if (keep != i) bucket.routes[keep] = bucket.routes[i];
                ++keep;
            }
            bucket.count = keep;
        }
        return removed;
    }

    // -- firmware helpers (knowledge horizon; not in the sim) ---------------
    void aliveNeighbors(uint32_t nowMs, std::vector<std::string>& out) const {
        out.clear();
        for (int i = 0; i < _linkCount; ++i) {
            const LinkQuality& lq = _links[i];
            if (lq.lastHeardMs != 0 && (nowMs - lq.lastHeardMs) <= NEIGHBOR_ALIVE_MS) {
                out.push_back(lq.neighbor);
            }
        }
    }

    // First gateway ever learned (the V1 mesh has a single sink; the sim
    // selects _gateway_ids[0]). Empty string => no gateway known.
    const char* knownGateway() const { return _knownGateway; }

    size_t neighborCount() const { return (size_t)_linkCount; }
    size_t routeCount() const {
        size_t n = 0;
        for (int b = 0; b < _bucketCount; ++b) n += (size_t)_buckets[b].count;
        return n;
    }

    // Ordered route list "nextHop:cost(%.6f),..." per gateway (test/stats).
    void routeSummary(const char* gateway, std::string& out) const {
        out.clear();
        const GatewayBucket* bucket = findBucket(gateway);
        if (bucket == nullptr) return;
        for (int i = 0; i < bucket->count; ++i) {
            char buf[48];
            std::snprintf(buf, sizeof(buf), "%s:%.6f", bucket->routes[i].nextHop,
                          bucket->routes[i].cost);
            if (!out.empty()) out += ",";
            out += buf;
        }
    }

    const LinkQuality* findLink(const char* neighbor) const {
        for (int i = 0; i < _linkCount; ++i) {
            if (std::strcmp(_links[i].neighbor, neighbor) == 0) return &_links[i];
        }
        return nullptr;
    }

    void reset() {
        _linkCount = 0;
        _bucketCount = 0;
        _knownGateway[0] = '\0';
    }

private:
    LinkQuality* findOrCreateLink(const char* neighbor) {
        LinkQuality* lq = const_cast<LinkQuality*>(findLink(neighbor));
        if (lq != nullptr) return lq;
        if (_linkCount < (int)MAX_NEIGHBORS) {
            lq = &_links[_linkCount++];
            std::strncpy(lq->neighbor, neighbor, MAX_NODE_ID);
            lq->p_success = 1.0;
            lq->historyLen = 0;
            return lq;
        }
        // Bounded table: evict the oldest entry (index 0), preserving order.
        for (int i = 0; i < (int)MAX_NEIGHBORS - 1; ++i) _links[i] = _links[i + 1];
        lq = &_links[MAX_NEIGHBORS - 1];
        std::strncpy(lq->neighbor, neighbor, MAX_NODE_ID);
        lq->p_success = 1.0;
        lq->historyLen = 0;
        lq->lastHeardMs = 0;
        return lq;
    }

    struct GatewayBucket {
        char gateway[MAX_NODE_ID + 1] = {0};
        Route routes[ROUTE_CACHE_MAX];
        int count = 0;
    };

    GatewayBucket* findOrCreateBucket(const char* gateway) {
        GatewayBucket* b = const_cast<GatewayBucket*>(findBucket(gateway));
        if (b != nullptr) return b;
        if (_bucketCount < (int)MAX_GATEWAYS) {
            b = &_buckets[_bucketCount++];
            std::strncpy(b->gateway, gateway, MAX_NODE_ID);
            if (_knownGateway[0] == '\0') std::strncpy(_knownGateway, gateway, MAX_NODE_ID);
        } else {
            b = &_buckets[0];  // evict the oldest bucket (bounded table)
            std::strncpy(b->gateway, gateway, MAX_NODE_ID);
            b->count = 0;
        }
        return b;
    }

    const GatewayBucket* findBucket(const char* gateway) const {
        for (int i = 0; i < _bucketCount; ++i) {
            if (std::strcmp(_buckets[i].gateway, gateway) == 0) return &_buckets[i];
        }
        return nullptr;
    }

    // Sim _sort: key = (cost, -rssi_dbm, next_hop) — ascending cost, then
    // higher RSSI first, then lexicographic next-hop (Python string order).
    static void sortBucket(GatewayBucket* bucket) {
        for (int i = 1; i < bucket->count; ++i) {
            Route key = bucket->routes[i];
            int j = i - 1;
            while (j >= 0 && worseThan(bucket->routes[j], key)) {
                bucket->routes[j + 1] = bucket->routes[j];
                --j;
            }
            bucket->routes[j + 1] = key;
        }
    }

    static bool worseThan(const Route& a, const Route& b) {
        if (a.cost != b.cost) return a.cost > b.cost;
        if (a.rssiDbm != b.rssiDbm) return a.rssiDbm < b.rssiDbm;
        return std::strcmp(a.nextHop, b.nextHop) > 0;
    }

    static bool isAlive(const char* nextHop, const std::vector<std::string>& alive) {
        for (size_t i = 0; i < alive.size(); ++i) {
            if (alive[i] == nextHop) return true;
        }
        return false;
    }

    LinkQuality _links[MAX_NEIGHBORS];
    int _linkCount = 0;
    GatewayBucket _buckets[MAX_GATEWAYS];
    int _bucketCount = 0;
    char _knownGateway[MAX_NODE_ID + 1] = {0};
};

} // namespace fadcr

#endif // FADCR_ROUTER_H
