# Mesh Protocol

> **TARGET DESIGN — NOT THE SHIPPED FIRMWARE (audit 2026-08-16).** This document specifies the *intended* V1/V2 binary protocol: authenticated compact binary frames, AES-CMAC MIC, CAD/CSMA, hop-by-hop ACKs, ROUTE_ADV routing, OTA — with **no uncontrolled flood broadcast**. The firmware shipped in this repository (`firmware/src/`) implements the **Arduino JSON flood prototype** and the simulator implements a simplified flood+FADCR model. See `docs/CONTRADICTION_REPORT.md` C2. Treat every "V1 uses …" sentence as the target design, not current behavior.
>
> **Security-layer update (2026-08-17):** the MIC/payload-encryption sentences below (AES-CMAC-64, optional AES-CTR) are the older V1 target design and are **superseded** — the shipped firmware now implements authenticated encryption as **RFC 8439 ChaCha20-Poly1305** (additive `ct` field, AAD over the immutable header, per-origin replay window, no fail-open). See `docs/MESH_SECURITY_REPORT.md` (incl. the spec change record §2).

## 1. Scope and parameters

V1 uses authenticated compact binary frames over SX1262 LoRa. It replaces the prototype JSON payload. Baseline PHY: 865.5 MHz, SF9, BW 125 kHz, CR 4/5, preamble 12, explicit header, CRC on, +22 dBm maximum subject to regional approval. Network ID, channel set, and legal duty limits are provisioning data.

The topology is destination-oriented multi-hop mesh: leaf nodes originate data, solar router nodes rendezvous and forward, gateways continuously receive and bridge to IP/storage. There is no uncontrolled flood broadcast.

## 2. Frame format

All multi-byte integers are big endian. Header is 18 bytes; payload is 0 to 192 bytes; MIC is 8 bytes. Frame length must be <= 218 bytes.

| Offset | Bytes | Field | Meaning |
|---:|---:|---|---|
| 0 | 1 | version | `0x01` |
| 1 | 1 | type/flags | high nibble type, low flags (`ACK_REQ`, `ACK`, `ALARM`, `FORWARDED`) |
| 2 | 2 | network_id | provisioned network discriminator |
| 4 | 4 | origin_id | immutable node ID |
| 8 | 4 | destination_id | gateway ID, node ID, or `0xffffffff` control broadcast |
| 12 | 3 | counter | per-origin monotonic 24-bit frame counter |
| 15 | 1 | hop_limit | origin 1..8, decremented by forwarder |
| 16 | 1 | path_cost | accumulated link cost, saturated |
| 17 | 1 | payload_len | actual payload bytes |
| 18 | N | payload | type-specific canonical binary fields |
| 18+N | 8 | MIC | AES-CMAC-64 over header and payload |

Reject before routing if length, version, network ID, payload length, or MIC fails. Nonces for optional AES-CTR payload encryption are `{network_id, origin_id, counter, type}`; encryption is enabled with a network policy flag. Never reuse a counter under one key. Checkpoint counter to NVS every 64 frames and reserve the next 64 values on boot.

### Types and payloads

| Type | Code | Payload |
|---|---:|---|
| `TELEMETRY` | 1 | timestamp u32, stage_mm i32, rise_mm_h i16, freeboard_mm u16, tilt_cdeg u16, batt_mv u16, solar_mv u16, temp_cdeg i16, health u32 |
| `ALARM` | 2 | telemetry subset + alarm bitmap u16 + onset timestamp u32 |
| `ACK` | 3 | ack_origin u32, ack_counter u24, status u8 |
| `ROUTE_ADV` | 4 | gateway_id u32, sequence u16, route_cost u8, validity_s u16 |
| `JOIN/CONFIG` | 5 | only commissioning or signed management window |
| `OTA_MANIFEST` | 6 | campaign ID, version, image size/hash/signature metadata |
| `OTA_CHUNK` | 7 | campaign ID u32, chunk index u16, data <= 160 B, chunk CRC32 |
| `OTA_STATUS` | 8 | campaign ID, bitmap/window, status/error |
| `COMMAND` | 9 | signed command ID, expiry, command TLV |

## 3. Routing

A router maintains up to 16 route entries `{gateway_id,next_hop,etx_cost,expiry,last_rssi,last_snr}`. A gateway sends `ROUTE_ADV` every 10 minutes and after restart. Each router authenticates it, adds local link cost, decrements hop limit, and rebroadcasts with jitter. Select the route with lowest cost, then stronger SNR, then lower next-hop ID. Expire routes after 30 minutes.

Data frames carry an intended destination but are transmitted to the selected next hop. A forwarder authenticates and replay-checks, decrements hop limit, increments path cost, recomputes MIC, applies jitter, and requests hop ACK. If no route exists, retain an alarm in journal and send only a bounded discovery request. Normal telemetry may wait for the next route advertisement.

A replay cache has 64 entries keyed by origin with highest counter plus a 32-frame bitmap window. Duplicate counters are not delivered or forwarded, but a duplicate unicast frame may be ACKed once to stop retries. Cache entries expire after 24 h.

## 4. CSMA, ACKs, and retries

Before each TX, radio performs CAD. Busy channel causes random exponential backoff: `slot = uniform(0, 2^k - 1)`, slot 100 ms, `k=0..4`. If CAD is busy through five attempts, defer normal data. Alarm frames receive a fresh randomized attempt in the next alarm window.

Unicast data uses hop-by-hop ACK, never an end-to-end ACK as a forwarding prerequisite. Receiver sends ACK after 20 to 60 ms randomized delay. Sender waits `T_ack = airtime(frame) + 400 ms`, retries up to 3 times at 300 ms, 900 ms, and 2.7 s randomized backoff. On exhaustion it marks the next hop suspect, attempts the alternate route once, then journals the frame. `ACK` frames have no ACK.

```mermaid
sequenceDiagram
 participant L as Leaf
 participant R as Router
 participant G as Gateway
 L->>L: CAD + randomized backoff
 L->>R: TELEMETRY ACK_REQ
 R-->>L: ACK(origin,counter)
 R->>R: replay check, route selection, jitter
 R->>G: TELEMETRY ACK_REQ, FORWARDED
 G-->>R: ACK(origin,counter)
 Note over G: persist and publish upstream
```

Forward jitter is 200 to 1200 ms normal and 50 to 300 ms alarm. A router limits forwarded normal traffic to 6 frames per rendezvous and alarm traffic to 12 frames. Enforce both legal regional duty constraints and a conservative local 1% rolling one-hour airtime budget. The radio task refuses transmissions that breach either budget.

## 5. Gateway behavior

Gateways keep radio in continuous RX, originate route advertisements, ACK valid unicast frames, retain raw frame/RSSI/SNR/route metadata, deduplicate at `(origin,counter)`, and bridge to MQTT/HTTPS independently of radio ACK. Backhaul failure must not stop mesh ACKs. Gateway commands and OTA manifests require the same authentication plus command signature and expiry.