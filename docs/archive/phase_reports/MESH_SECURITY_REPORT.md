# Mesh Security Layer — Implementation & Verification Report

**Date:** 2026-08-17
**Status:** MESH SECURITY LAYER IMPLEMENTED — firmware, tests, and parity gate all green.
**Scope:** RFC 8439 ChaCha20-Poly1305 authenticated encryption for all mesh traffic, per the
MESH SECURITY LAYER IMPLEMENTATION MISSION.

---

## 1. What was implemented

| Component | File(s) | Notes |
|---|---|---|
| ChaCha20 (RFC 8439 §2.1–2.4) | `firmware/src/crypto/chacha20poly1305.{h,cpp}` | Block function + stream XOR, portable C++, no heap |
| Poly1305 (RFC 8439 §2.5) | same | Streaming 5×26-bit limb core (donna structure), 64-bit intermediates, no `__int128` (MSVC + Xtensa GCC) |
| AEAD_CHACHA20_POLY1305 (RFC 8439 §2.8) | same | Constant-time tag compare, truncated-tag rejection, plaintext released only after verify |
| Base64 | `firmware/src/crypto/base64.h` | Wire codec for the `ct` field; invalid input rejected, not silently decoded |
| MeshSecurityManager | `firmware/src/mesh_security.{h,cpp}` | Key store, netId, nonce construction, per-origin replay window, command envelope |
| Packet layer | `packet_manager.{h,cpp}` | Additive `ct` field on `MeshPacket`; encrypted-frame parse branch |
| Routing integration | `lora_manager.{h,cpp}` | Encrypt payloads at TX, decrypt+verify+replay-check at RX, keep routing metadata clear |
| Config/provisioning | `config_manager.{h,cpp}`, `telemetry_manager.cpp` | `securityEnabled` + `securityNetId` in NVS; 64-hex key provisioning via serial (`KEY`), dev-default key documented |

### Wire model (additive, backward compatible)

- **Data frames:** the telemetry object is encrypted into a base64 `ct` field; routing metadata
  (`node/seq/hops/snd/nh/rt`, ADV cost) stays **clear** — relays can forward without the key.
  Route ADVs (`isAdv`) are pure routing metadata and are never encrypted.
- **Command frames:** `{"tgt","nonce","ct"}` envelope — the inner `{cmd,node,nonce}` JSON is
  encrypted; target and nonce stay clear for addressing.
- **AAD** binds the immutable end-to-end header (`type || nodeId || seq`); per-hop fields
  (`hops/snd/nh`) are deliberately **not** in the AAD so relays can re-stamp them without
  breaking the origin's tag.
- **Nonce (96-bit, RFC 8439), unique per (key, origin, counter):**
  `netId(4B BE) || FNV-1a-32(originId)(4B BE) || seq(4B BE)`; command nonce uses the target
  hash + a strictly monotonic command counter. TX uniqueness of `seq` is guaranteed by the
  NVS-checkpointed monotonic sequence counter (reserve-64-on-boot per `MESH_PROTOCOL.md`).
- **Replay protection:** bounded per-origin last-seen table (16 origins, oldest evicted).
  `seq < lastSeen` rejected; `seq == lastSeen` accepted only for a failover retry (`isRetry`)
  whose tag verifies (identical retransmission). **No fail-open anywhere**: with security
  enabled, plaintext data frames are rejected; with security disabled, encrypted frames are
  rejected; a wrong key, flipped bit, tampered AAD, truncated tag, or length mismatch always
  closes.

### Documented caveats (not hidden)

1. **nodeId hash collision:** the nonce uses a 32-bit FNV-1a hash of the origin ID. A
   deliberate collision attack is out of scope for V1 (attacker needs the key to mint
   valid frames anyway); a collision merely narrows the per-origin replay window.
2. **Successes-only observation:** no per-hop ACK exists yet, so the crypto layer has no
   feedback path into the FADCR ETX observer — unchanged from the FADCR port.
3. **mbedTLS not used:** the ESP32-S3 SDK ships mbedTLS ChaCha20-Poly1305, but it is gated
   behind ESP-IDF Kconfig options. One portable RFC 8439 implementation is used on **both**
   targets so the native tests exercise exactly the shipped code. Swapping to the
   hardware/SDK path is a possible future hardening, not a requirement.

## 2. Spec change record (honest divergence)

The mission mandates **ChaCha20-Poly1305 as "defined in the project specification."**
Repository evidence says otherwise, and this is recorded rather than papered over:

- `docs/MESH_PROTOCOL.md` §1/§4 and `docs/SECURITY_GAP_REPORT.md` specify the V1 security
  layer as **AES-CMAC-64 MIC + optional AES-CTR payload encryption** (with nonce
  `{network_id, origin_id, counter, type}`).
- A repository-wide search for `ChaCha` / `Poly1305` / `RFC 8439` returns **zero matches**
  in any spec, code, or doc.
- The mission's ABSOLUTE RULES explicitly forbid AES and mandate ChaCha20-Poly1305 three
  separate times.

**Decision:** follow the mission's explicit, repeated crypto directive. The implementation is
anchored to the RFC 8439 test vectors (§2.3.2 block, §2.4.2 cipher, §2.5.2 Poly1305, §2.6.2
keygen, §2.8.2 AEAD) and to an independent Python reference
(`tests/security_parity/reference_chacha.py`, written from the RFC text with bigint math).
The wire change is additive (`ct` field), so the AES-CMAC/AES-CTR text in
`MESH_PROTOCOL.md` remains the documented older V1 target design; any follow-on mission
that restores AES must treat this report as the change record and re-run the parity gate.

**A subtle RFC 8439 detail found and fixed during implementation:** the Poly1305 pad bit for a
**partial final block** sits at 2^(8·len) (the `0x01` octet one past the message), not 2^128.
Confirmed against the RFC §2.5 text ("add one bit beyond the number of octets … all the way
down to 2^8") and the §2.5.2 worked example (block `0x7075` → `0x017075`). An initial
implementation that applied 2^128 to every block failed the §2.5.2 vector and was corrected.

## 3. Verification evidence

### 3.1 RFC 8439 vectors (native suite, `test_security_rfc_vectors_and_fixtures`)

| Vector | Result |
|---|---|
| §2.3.2 ChaCha20 block function | PASS |
| §2.4.2 ChaCha20 cipher ("sunscreen", 114 B) | PASS |
| §2.5.2 Poly1305 MAC (34-byte message, partial final block) | PASS |
| §2.6.2 Poly1305 one-time key generation | PASS |
| §2.8.2 AEAD_CHACHA20_POLY1305 (with AAD) | PASS |
| 39 differential AEAD cases vs the Python reference (lengths 0/16/200 B × AAD 0/12 B, ciphertext+tag byte-exact, decrypt round-trip) | PASS |

### 3.2 Tamper / replay (no fail-open)

- 8 tamper cases: ciphertext bit-flip, tag bit-flip, AAD bit-flip, wrong key, wrong nonce,
  truncated tag (8 of 16), length mismatch, forged empty-plaintext tag — **all rejected**.
- Replay: same-seq resend rejected; identical failover retry (`isRetry`) accepted; old-seq
  rejected after a newer seq; per-origin counters independent; wrong-key open never succeeds.
- Manager counters: `authFailures` / `replayRejects` accumulate per instance and are asserted.

### 3.3 Mesh integration

- TX path seals the payload before routing; RX path verifies AAD + tag + replay window
  **before** any routing decision; plaintext frames rejected when security is enabled;
  encrypted frames rejected when disabled; ADV frames remain clear and routeable.

## 4. Performance (measured, native host MSVC x64)

| Metric | Value |
|---|---|
| `aead_encrypt` (200 B payload, incl. tag), avg | **≈ 11.9 µs/op** (11 878–11 945 ns across runs) |
| `aead_decrypt` (200 B payload, incl. verify), avg | **≈ 11.9 µs/op** (11 916–11 920 ns) |
| `MeshSecurityManager` `sizeof` | **416 B** (fixed arrays; replay table 16 × 20 B; no heap) |
| `FadcrRouter` `sizeof` (unchanged) | 6 272 B |
| `selectRoute` (unchanged, regression check) | ≈ 58 ns/op |

Frame budget: 256 B max plaintext → ≤ 272 B ciphertext+tag → ≤ 364 B base64 `ct`; the LoRa
RX path is heap-free and the 512 B length guard holds.

## 5. Build + gates (2026-08-17)

| Gate | Result |
|---|---|
| Native suite (`test\run_native_msvc.bat`) | **40 Tests, 0 Failures** (34 → 40 with the 6 security tests) |
| ESP32-S3 build (`platformio run -e esp32s3-devkitc-1`) | **SUCCESS** — RAM **9.6 %** (31 348 B), Flash **14.3 %** (478 909 B), **0 warnings** |
| Security parity gate (`python tests/security_parity/run_parity.py`) | **PARITY: PASS** (fixture drift check byte-identical + firmware replay) |
| Simulation suite (`python simulation/test_simulator.py`) | **127 asserts, 0 failures** (unchanged) |
| FADCR parity gate (`python tests/fadcr_parity/run_parity.py`) | PASS (no routing regression) |

Delta vs the FADCR-final gate (RAM 9.4 %, Flash 13.9 %): **≈ +0.5 kB RAM, ≈ +14 kB flash**
(computed from the platformio rounded percentages; the exact measured end-states are the
31 348 B / 478 909 B above). The ESP32 build also required and received two
portability fixes in the new provisioning code (`putString` with `std::string` →
`.c_str()`, `String` → `std::string` via `.c_str()`), which the native mock had masked.

## 6. Exit condition

| Condition | Status |
|---|---|
| [IMPLEMENTED] Encryption (ChaCha20) | YES |
| [IMPLEMENTED] Authentication (Poly1305) | YES |
| [IMPLEMENTED] Packet protection | YES |
| [IMPLEMENTED] Replay protection | YES |
| [IMPLEMENTED] Nonce management | YES |
| [IMPLEMENTED] Key management framework | YES |
| [IMPLEMENTED] Unit tests | YES (40/40 native) |
| [IMPLEMENTED] Integration tests | YES (mesh + config) |
| [IMPLEMENTED] ESP32 build passes | YES |
| [IMPLEMENTED] Simulation tests pass | YES (127/127) |
| [IMPLEMENTED] Parity tests (simulation ↔ firmware) | YES (RFC-verified Python reference) |
| [IMPLEMENTED] No routing regressions | YES (FADCR parity + mesh integration green) |

**MESH SECURITY LAYER IMPLEMENTED.** No deployment, field, or hardware readiness is claimed —
the layer is code-verified, not HIL-verified; the bench 2-node link test remains the next
hardware validation.
