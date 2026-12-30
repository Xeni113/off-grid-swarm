# Off-Grid Swarm: A LoRa Mesh for River-Stage Telemetry in the Brahmaputra Basin

**V3.0 technical paper draft · 30 December 2026**

**Evidence convention.** **[VERIFIED]** denotes a reproducible source/configuration or software-simulation result; it does not imply calibrated field performance. **[PROPOSED]** denotes future work that has not been conducted. All routing numbers below are seeded synthetic model results, not field measurements.

## Abstract

This paper describes an offline-first, ESP32/LoRa research prototype intended to collect water-stage observations and relay alerts when cellular service is unavailable. The V3.0 architecture uses floating sensor nodes, a fixed shore relay, and a LoRa-to-USB gateway. A packed 48-byte packet carries telemetry and routing metadata protected by CRC-16/CCITT-FALSE. A Fluid-Aware Dynamic Cost Routing (FADCR) score combines link quality, buoy motion, relay battery state, and hop count. A deterministic simulation evaluates FADCR, shortest-hop routing, and controlled flooding on three synthetic flood-network scenarios. Across five source nodes and 400 trials per source/scenario, controlled flooding has the highest modeled packet-delivery ratio (PDR) in all scenarios. FADCR does not improve modeled PDR over shortest-hop routing, but has lower modeled latency and recovery time in the two degraded scenarios. These results characterize a comparative simulation only: propagation, sensors, flood-stage accuracy, and energy use have not been validated in the field.

**Index Terms—** flood monitoring, LoRa, ESP32, mesh networking, FADCR, packet delivery ratio, Brahmaputra.

## I. Introduction and Brahmaputra Flood Context

Seasonal monsoon rainfall and river dynamics make timely local water observations valuable for communities and researchers in the Brahmaputra basin. Communications may be intermittent during severe weather or infrastructure disruption. This project investigates whether low-cost sensor nodes can preserve and forward short observations using a local radio mesh rather than depending on a cloud service.

The engineering objective is a research instrument and demonstrator, not an operational warning system. Stage thresholds are site-specific configuration values; this prototype has not established hydrologic accuracy, warning lead time, geographic coverage, or safe public-alert performance. Any deployment must operate alongside official forecasts and a human escalation procedure.

The contributions are (i) a role-based ESP32/LoRa architecture, (ii) a compact telemetry/SOS/ACK packet, (iii) a route metric that explicitly accounts for link, motion, battery, and hop costs, and (iv) a seeded software comparison against two routing baselines. The system and packet drawings are provided in the [architecture diagram](diagrams/system_architecture.svg) and [frame diagram](diagrams/packet_frame_48b.svg).

## II. Hardware and 48-Byte Protocol Architecture

### A. Node roles and verified configuration

**[VERIFIED]** The configured prototype uses ESP32-WROOM-32-compatible boards and a 433.92 MHz SX1278 LoRa link. The production roles are a buoy sensor/relay, fixed anchor relay, and gateway bridge. The hardware map assigns LoRa SPI SCK/MISO/MOSI to GPIO 18/19/23; NSS is probed at GPIO 27 and then GPIO 5, with RESET 14 and DIO0 26. BMP280 and MPU-family sensors share I²C on GPIO 21/22. The JSN-SR04T uses one of two TRIG/ECHO pairs (4/2 or 32/33); a 5 V ECHO requires level shifting to ESP32-safe voltage. NEO-6M UART uses ESP32 RX/TX GPIO 16/17 at 9600 baud. Battery-divider measurement is assigned to GPIO 34.

The firmware has five build environments: `buoy_01` (role 1, ID 1), `buoy_02` (role 1, ID 2), `anchor_01` (role 2, ID 201), `gateway` (role 0, ID 0), and `buoy_sim` (buoy role with hydrology simulation). **[VERIFIED]** All five compile in the configured offline PlatformIO environment. A successful compile verifies buildability only; it is not hardware-in-the-loop validation.

### B. Packet frame

V3.0 uses a packed 48-byte little-endian `SwarmPacket`. Bytes 0–9 hold the header: magic, version, packet type, source/destination, last/next hop, hop count, TTL, and alert level. Bytes 10–19 hold sequence number, fault mask, battery millivolts, and route cost. Bytes 20–33 hold distance, water stage, rate of rise, temperature, pressure, tilt, and motion. Bytes 34–43 hold latitude/longitude scaled by \(10^7\), satellite count, and GPS validity. Bytes 44–45 are reserved and zero; bytes 46–47 hold CRC-16/CCITT-FALSE, calculated over bytes 0–45 (polynomial `0x1021`, initial value `0xFFFF`, no reflection).

Packet types include telemetry, SOS, ACK, and beacon. Relays update the last-hop/hop/TTL information; SOS handling prioritizes repeated transmissions and a gateway acknowledgment. The gateway converts received records to newline-delimited JSON over USB serial. The exact byte offsets and field encodings are shown in the [48-byte frame diagram](diagrams/packet_frame_48b.svg).

## III. Fluid-Aware Dynamic Cost Routing (FADCR) Formulation

For a candidate next hop \(j\) from node \(i\), the V3 firmware cost is:

\[
C_{ij}=0.40L_{ij}+0.25D_i+0.20B_i+0.15H_j ,
\]

where \(L_{ij}\) is normalized link penalty derived from RSSI/SNR, \(D_i\) is normalized motion/drift penalty (fixed relays use zero drift cost), \(B_i\) is battery-depletion cost, and \(H_j\) is normalized hop distance to the gateway. Lower cost is preferred; stale neighbors expire, and a fresh usable direct gateway can be selected directly. The intent is to avoid a route that looks short but depends on a weak, unstable, or depleted relay. The decision flow is illustrated in the [FADCR diagram](diagrams/fadcr_routing_flow.svg).

The benchmark is not an exact firmware replay. Its normalized reference cost uses the weights recorded in the simulation summary: 0.45 link quality, 0.20 residual energy, 0.20 hop count, and 0.15 alert-priority/hop term. Thus, the benchmark result should be interpreted as a controlled algorithm comparison under its own stated model, not as measured behavior of the embedded router. This distinction is necessary when comparing benchmark numbers with firmware cost values.

## IV. Experimental and Simulation Evaluation

### A. Method

**[VERIFIED — SIMULATION]** Results below are the checked-in reproducible benchmark summary associated with `benchmarks/fadcr_comparison.csv`. The model uses seed **20261229**, **400 trials per source per scenario**, five source nodes, a nine-node graph including the gateway, and 14 links. Scenarios are Baseline Calm; Monsoon Drift & Link Degradation, which degrades selected edges; and Node Battery Depletion/Failure, which removes a relay and lowers energy on other relays. The summary aggregates results over five sources for each algorithm/scenario pair.

The three strategies are FADCR, minimum-hop selection, and controlled flooding. PDR is generated by seeded link-success draws. Latency assumes a modelled per-hop delay with an added scenario/algorithm recovery term; energy is a model estimate per delivered packet; and the recovery-time values are configured comparative scenario estimates. None of these quantities is an instrument reading.

### B. Results

**Table I — [VERIFIED — SIMULATION] Aggregate seeded model results.**

| Scenario | Strategy | Mean PDR (%) | Mean latency (ms) | Energy/delivered packet (J) | Recovery (ms) |
|---|---|---:|---:|---:|---:|
| Baseline Calm | FADCR | 46.85 | 384.00 | 0.14819 | 0 |
| Baseline Calm | Shortest-Hop | 49.95 | 336.00 | 0.13085 | 0 |
| Baseline Calm | Controlled Flooding | 90.20 | 379.86 | 0.14069 | 0 |
| Monsoon Drift & Link Degradation | FADCR | 43.25 | 948.00 | 0.15022 | 540 |
| Monsoon Drift & Link Degradation | Shortest-Hop | 46.95 | 1,956.00 | 0.13085 | 1,620 |
| Monsoon Drift & Link Degradation | Controlled Flooding | 88.25 | 700.72 | 0.14274 | 315 |
| Node Battery Depletion/Failure | FADCR | 42.75 | 1,200.00 | 0.16779 | 840 |
| Node Battery Depletion/Failure | Shortest-Hop | 43.50 | 2,850.00 | 0.14353 | 2,520 |
| Node Battery Depletion/Failure | Controlled Flooding | 55.40 | 851.42 | 0.10550 | 490 |

Controlled flooding yields the highest modeled PDR in all three scenarios. In the calm case, FADCR has 3.10 percentage points lower PDR than shortest-hop routing, 48 ms higher latency, and higher modeled energy. Under monsoon degradation, FADCR’s modeled latency and recovery time are lower than shortest-hop (948 versus 1,956 ms and 540 versus 1,620 ms), but its PDR is also lower (43.25% versus 46.95%) and its energy estimate higher (0.15022 versus 0.13085 J). Under battery depletion, FADCR again has lower modeled latency/recovery than shortest-hop, while PDR is 0.75 percentage points lower and energy is higher. These trade-offs do not support a general claim that FADCR improves delivery; they motivate field measurements and model calibration.

## V. Limitations, Safety, and 433.92 MHz ISM Compliance

**[VERIFIED]** The evaluation is a deterministic software experiment, not a radio or hydrology trial. Its graph and RSSI/SNR values are synthetic; per-hop outcomes are independent; and it does not model measured propagation, correlated fading, interference, retransmission timing, duty-cycle constraints, environmental sensor error, or site geography. Latency, recovery, and energy outputs are comparative estimates. A packet checksum detects accidental corruption but does not authenticate senders or provide cryptographic integrity.

The prototype is not certified for life-safety use. Ultrasonic stage depends on transducer datum, geometry, surface conditions, and calibration. Warning/critical thresholds require site-specific hydrology review. GPS can be unavailable indoors; that condition does not establish a fault in unrelated sensors. Enclosures, lightning protection, corrosion resistance, mooring, power/charging, and safe access require independent qualification.

Operation at 433.92 MHz is **not universally license-exempt**. Before transmitting, the operator must confirm the national allocation and applicable authorization (including India’s WPC requirements where relevant), permitted channel/bandwidth, equipment approval, conducted power/EIRP, antenna gain, spurious emissions, and airtime/duty-cycle limits. Use a matched antenna and keep it connected during transmission. No regulatory approval is implied by this paper or the firmware configuration.

## VI. Conclusion and Field Roadmap

V3.0 provides a buildable multi-role ESP32 firmware architecture, a 48-byte CRC-protected telemetry frame, an offline gateway/dashboard workflow, and a reproducible three-strategy simulation. The simulation shows that controlled flooding has stronger modeled delivery in this particular topology, while FADCR can reduce modeled latency and recovery time versus shortest-hop under two degraded scenarios at the cost of lower PDR and higher estimated energy. This is a model-specific trade-off, not a field performance claim.

**[PROPOSED — FIELD TRIAL]** Next steps are to (1) calibrate the ultrasonic sensor against a surveyed datum and document its blind zone; (2) compare GPS and tilt readings against references; (3) conduct supervised two-node and three-node LoRa trials under authorized radio settings; (4) log sequence, RSSI/SNR, PDR, battery voltage, and stage alongside independent reference instruments; (5) characterize route recovery and energy with repeated runs and uncertainty intervals; and (6) review enclosure, charging, maintenance, and community operating procedures. Only after those gates should a separate report assess whether the design is suitable for any operational role.

### References

[1] Xeni113, “Off-Grid Swarm (Buoy-Bots),” project source, V3.0 firmware, benchmark generator, architecture notes, and field deployment guide, 2026.

[2] International Telecommunication Union, *Radio Regulations*, 2024 ed., Article 5, frequency allocations. National rules and authorizations take precedence for deployment.
