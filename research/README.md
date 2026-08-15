# Research & Engineering Evaluation - Off-Grid Swarm

This directory houses our engineering studies, evaluations of network architectures, and protocol trade-off research for hydrological monitoring swarms.

---

## Current Research Focus

### 1. [Protocol Evaluation](file:///C:/Users/Asus/.gemini/antigravity/scratch/off-grid-swarm/research/protocol_evaluation.md)
Detailed analysis comparing flooding mesh networks against other mesh structures (such as AODV-based routing, LoRaWAN, and Zigbee/Thread) for low-power, flood-warning applications.

### 2. Duty Cycle & Timing Windows
Analysis of active-listening synchronization mechanisms for deep-sleeping nodes. Since LoRa transmissions are slow and collision rates increase with packet length, synchronizing wake/sleep times between nodes is essential to avoid broadcast collisions.
*(Future V1/V2 research item.)*
