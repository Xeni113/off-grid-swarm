# Security Gap Report

> **UPDATE (2026-08-17):** the V1 binary-protocol items below (AES-CMAC-64 MIC, optional
> AES-CTR encryption) are the older target design and are **superseded**. The shipped
> firmware now implements authenticated encryption as **RFC 8439 ChaCha20-Poly1305** —
> encryption of all data/command payloads, AAD over the immutable frame header, per-origin
> replay window with failover-retry exemption, network-id in the nonce, 64-hex key
> provisioning over serial, no fail-open. Verified: RFC vectors, 39 differential parity
> cases, tamper/replay rejection, 40/40 native tests, ESP32 build 0 warnings.
> See `docs/MESH_SECURITY_REPORT.md` (spec change record in §2). Still open from the
> plan below: NVS-persisted replay window, command expiry, Secure Boot, HIL radio-path
> verification. — Off-Grid Swarm

**Date:** 2026-08-15
**Scope:** Authentication, encryption, replay protection, packet validation, key management across the JSON prototype and the V1 binary protocol design.
**Status legend:** ✅ IMPLEMENTED · 🟡 V1-SPECIFIED · ❌ ABSENT

---

## 1. Threat model (Assam flood deployment)

| Threat | Scenario | Impact if realized |
|---|---|---|
| Spoofing | Attacker injects false stage/alarm frames | False evacuation trigger or missed flood alarm |
| Replay | Old valid frame replayed during a crisis | Confused state at gateway; false alarms |
| Eavesdropping | Payload sniffing | Stage/battery data exposure (low sensitivity, but real) |
| Jamming/DoS | Continuous CAD-blocking | Mesh starvation (mitigation: regulatory duty limits) |
| Physical tampering | Node theft / probe interference | Data loss; detection via tilt + alarm latch |
| Firmware tampering | Malicious OTA image | Node compromise (gateway/recovery exposure) |

The V1 deployment is not adversarial-critical (public flood telemetry), but **integrity and replay protection are mandatory**: a flood-warning network that can be spoofed is worse than none.

---

## 2. Component audit

### 2.1 Packet validation — ✅ (new, this pass)
- **Frame length guard:** RX path rejects frames > 512 B before buffering (`lora_manager.cpp`).
- **Structural validation:** `deserializeMesh` requires mandatory keys; `deserializeTelemetry` too.
- **Plausibility bounds** (`packet_manager.cpp`): hop budget ≤ 8 (protocol constant, not data); water/stage ≤ 100 m; battery ≤ 100%; temperature −100…+150 °C; tilt 0…180°; solar ≤ 30 V. Out-of-range frames are dropped **before** routing — this blocks both corrupted frames and naive spoofing of impossible telemetry.
- **Result:** a corrupted or hostile JSON frame can no longer poison the dedup cache, hop counter, or alarm logic.

### 2.2 Replay protection
- **Prototype:** dedup cache is a weak replay defense (32 slots, RAM-only, no per-origin counters) — ❌ not sufficient.
- **V1 spec (`MESH_PROTOCOL.md`):** per-origin monotonic 24-bit counter + 64-entry cache + 32-frame bitmap window, 24 h expiry; counter checkpoint to NVS every 64 frames with 64-value reservation on boot; nonce `{network_id, origin_id, counter, type}` — 🟡 specified, not implemented.

### 2.3 Authentication (integrity / origin)
- **Prototype:** none. A frame's `node` string is self-declared — ❌ spoofable.
- **V1 spec:** AES-CMAC-64 MIC over header + payload with a per-network key; MIC checked before routing; `network_id` discriminator; JOIN/CONFIG only in commissioning windows — 🟡 specified.

### 2.4 Encryption (confidentiality)
- **Prototype:** none (JSON plaintext) — acceptable for lab.
- **V1 spec:** optional AES-CTR payload encryption gated by a network policy flag, nonce from `{network_id, origin_id, counter, type}`; counter reuse forbidden under one key — 🟡 specified.

### 2.5 Key management
- **Prototype:** none — ❌.
- **V1 spec:** network keys are provisioning data (never broadcast); identity/keys immutable through OTA; ESP-IDF Secure Boot V2 + flash encryption; Ed25519 application-signing key kept offline; MAC alone is insufficient for firmware authorization (`OTA_UPDATE_STRATEGY.md`) — 🟡 specified.
- **Design constraint honored:** no key material ever leaves commissioning, and a node without credentials enters USB commissioning mode, never an open mesh (`FIRMWARE_ARCHITECTURE.md` §3).

### 2.6 Command integrity
- **Prototype:** provisioning commands are local serial only (not on-air) — ✅ locally safe.
- **V1 spec:** signed commands with ID + expiry; OTA manifests signed (Ed25519); `ACTIVATE` is a distinct signed command with randomized reboot window — 🟡 specified.

### 2.7 Firmware update security
- **V1 spec complete:** signed CBOR manifest, SHA-256 image hash, chunk CRC32, A/B rollback, self-test confirm within 120 s, recovery partition, downgrade rejection — 🟡 specified in `OTA_UPDATE_STRATEGY.md`, no implementation yet (correctly deferred to ESP-IDF).

---

## 3. Implemented protections (this pass)

1. Frame length guard on the RX hot path (heap-free).
2. Structural + plausibility validation of every inbound frame before dedup/routing.
3. Alarm-latch integrity: latched alarm cannot be silently cleared by a replay of a pre-alarm frame (clear requires a fresh below-threshold sample).
4. Provisioning is serial-only and validated (out-of-range values rejected).
5. Degraded sensing-only mode never fabricates data; fault flags are explicit.

---

## 4. Priority implementation plan (V1 binary protocol)

| # | Item | Why | Effort | Blocked by |
|---|---|---|---|---|
| 1 | AES-CMAC-64 MIC + `network_id` check before routing | Integrity + origin + network isolation | 2–3 d | ESP-IDF port |
| 2 | Per-origin counter + bitmap replay window (NVS checkpointed) | Replay protection across sleep/restart | 2 d | ESP-IDF port |
| 3 | Hop-ACK with counter echo | Link-layer reliability feeds ETX + detects replay of ACKs | 1–2 d | ESP-IDF port |
| 4 | AES-CTR payload encryption (policy flag) | Confidentiality | 1 d | #1 |
| 5 | Secure Boot V2 + flash encryption enable | Firmware tamper resistance | 1 d (config) | Production build |
| 6 | Key provisioning flow (commissioning windows, offline signing) | Key hygiene | 2–3 d | #1, #5 |

## 5. Explicitly out of scope (with reason)

- **Gateway-side PKI/HTTPS** — gateway is mains-powered and separately managed; see `OTA_UPDATE_STRATEGY.md`.
- **Anti-jamming** — not a security control at this layer; regulatory duty limits + frequency hopping are the mitigations.
- **Post-quantum crypto** — premature; revisit if the threat model changes.

## 6. Verdict

| Layer | Status |
|---|---|
| Packet validation | ✅ Implemented + tested (prototype) |
| Replay protection | 🟡 Specified (V1) — prototype relies on dedup only |
| Authentication (MIC) | 🟡 Specified (V1) |
| Encryption | 🟡 Specified (V1) |
| Key management | 🟡 Specified (V1) |
| Secure OTA | 🟡 Specified (`OTA_UPDATE_STRATEGY.md`) |

**Bottom line:** the prototype is now structurally hardened (no malformed/spoofed-impossible frames enter the mesh), but the JSON prototype remains **unauthenticated by design**. A pilot deployment must not run before the V1 binary protocol with MIC + replay window lands. The security work is 100% specified — it is an implementation task, not a design task.
