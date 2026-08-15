# Hydrological Swarm Protocol Evaluation

This document evaluates the selection of a communication routing protocol for the **Off-Grid Swarm** water-level sensing project.

---

## 1. Candidate Architectures

We evaluated four protocol topologies for the remote river-monitoring application:

1. **LoRaWAN (Star-of-Stars)**
2. **LoRa Mesh Flooding (Implemented)**
3. **Reactive Distance Vector Routing (e.g. AODV / DSR)**
4. **Synchronous Time-Division Mesh (e.g. TSMP / Thread)**

---

## 2. Quantitative Comparison

| Criteria | LoRaWAN (Star) | Mesh Flooding (Deduplicated) | AODV Mesh | TSMP (Time-Sync) |
|---|---|---|---|---|
| **Max Network Depth** | 1 Hop | 5 - 10 Hops | 5 - 15 Hops | 10+ Hops |
| **Routing Table Overhead**| None | None (Memory Table) | High (Discovered Paths)| Medium (Time Slots) |
| **Power Consumption** | Ultra-Low (15uA) | Low-Medium (Edge vs. Route) | Medium (Active CPU) | Low (~25uA) |
| **Self-Healing Speed** | Instant | Instant | Slow (Path Discovery) | Moderate (Sync-up) |
| **Firmware Complexity** | Medium (LoRaWAN Stack)| Low (Simple deduplication) | High (Route Requests) | Extremely High |
| **Resilience to Node Loss**| Low (Single point gateway) | High (Multi-path delivery) | Moderate | High |

---

## 3. Rationale for Flooding Mesh with Deduplication

The Off-Grid Swarm selects **LoRa Mesh Flooding with Deduplication** for the following engineering reasons:

### 3.1 Zero Setup Routing
Traditional mesh protocols (like AODV or Zigbee) require path establishment phases (Route Request / Route Reply exchanges). In flash-flood scenarios, nodes may float away or be destroyed, causing constant topology changes. Path discovery overhead would exhaust the battery. Flooding mesh does not establish paths; packets find their way dynamically through whichever nodes are alive.

### 3.2 Simplified Deduplication
By adding `node` ID and a packet `seq` (sequence counter) to the JSON header, we avoid broadcast storms. A simple in-memory circular cache (size 32) of seen packets:
```cpp
bool isDuplicate(node, seq);
```
guarantees that each node only transmits any packet once, preventing exponential packet duplication.

### 3.3 Multi-Path Redundancy
Because packets flood in all directions, if a routing node is destroyed by flood waters mid-transmission, adjacent nodes still receive and propagate the signal. This eliminates single-point-of-failure routing bottlenecks.

### 3.4 Duty Cycle & Collision Trade-offs
Because LoRa transmissions take a long time on-air (slow data rate, high SF), flooding runs the risk of packet collisions if nodes rebroadcast at the same time. The Off-Grid Swarm mitigates this via:
- **Randomized Backoff Delay**: Nodes wait a random interval (100ms - 500ms) before forwarding.
- **Short Packets**: Payload size is optimized to keep time-on-air below 100ms.
