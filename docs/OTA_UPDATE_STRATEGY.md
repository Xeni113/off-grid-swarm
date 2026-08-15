# OTA Update Strategy

## 1. Safety model

OTA is opt-in, signed, resumable, energy-aware, and A/B rollback protected. It updates ESP32-S3 applications over a gateway-assisted LoRa mesh. It must never replace the factory recovery partition, modify node identity/network keys, bypass secure boot, or run while battery safety policy forbids it.

Production prerequisites: ESP-IDF Secure Boot V2 enabled, flash encryption enabled, immutable public verification key in eFuse or recovery image, HTTPS-authenticated gateway control plane, and an application signing key kept offline. A MAC alone is insufficient for firmware authorization.

## 2. Partition and manifest

Use `factory` recovery plus equal `ota_0` and `ota_1` application slots and ESP-IDF `otadata`, as specified in `FIRMWARE_ARCHITECTURE.md`. The bootloader selects a pending image once. The new application must self-test and call `esp_ota_mark_app_valid_cancel_rollback()` within 120 s or bootloader rollback occurs.

The signed canonical CBOR manifest contains:

| Field | Purpose |
|---|---|
| `campaign_id` u32, `target_hw`, `min_bootloader` | scope and compatibility |
| `version`, `build_id`, `image_size` | identification and bounds |
| `sha256` | final image integrity |
| `chunk_size` (160 B), `chunk_count` | transfer geometry |
| `not_before`, `expires_at` | replay/expiry protection |
| `min_battery_mv`, `requires_solar` | energy gate |
| `signature` | Ed25519 signature over all preceding canonical fields |

Reject a manifest with invalid signature, expiration, incompatible hardware, image too large, downgrade below stored minimum version, duplicate campaign conflict, or insufficient space.

## 3. Campaign flow

```mermaid
sequenceDiagram
 participant C as Control plane
 participant G as Gateway
 participant N as Node
 C->>G: signed manifest and image
 G->>N: OTA_MANIFEST (repeated control windows)
 N->>N: verify signature, energy, storage
 N-->>G: OTA_STATUS ACCEPT / reason
 loop selective repeat windows
  G->>N: OTA_CHUNK[index,data,CRC32]
  N->>N: verify chunk CRC, write inactive slot
  N-->>G: OTA_STATUS bitmap/window
 end
 N->>N: SHA-256 inactive image, verify signature
 N-->>G: OTA_STATUS READY
 G->>N: signed ACTIVATE(campaign,expiry)
 N->>N: set boot partition and reboot
 N->>N: self-test then confirm or roll back
```

Gateway holds the complete signed image and acts as distributor. Router nodes may cache **validated encrypted chunks** only when their energy/storage policy permits, but never originate an image or approve activation. OTA data uses mesh routing, hop ACK, and bounded retries from `MESH_PROTOCOL.md`; campaign control is priority above normal telemetry but below alarm traffic.

## 4. Chunking, resume, and pacing

Chunk payload is at most 160 bytes to fit frame overhead and conservative SX1262 airtime. Write each validated chunk directly to the inactive OTA partition with `esp_ota_write_with_offset`. Maintain in NVS a two-copy CRC-protected receipt journal `{campaign_id, manifest_hash, chunk_count, bitmap_generation, bitmap_crc}`. The bitmap identifies received chunks and permits restart/deep-sleep resume. Update it after every 16 chunks or before sleep, not on every chunk.

Gateway sends a sliding window of four chunks and requests status at least every window. Node responds with missing indices/ranges. Retry each chunk three times at link layer, then defer the range to the next campaign window. Stop a campaign after 24 h without progress, on a new alarm, on brownout guard, or after two flash write failures. Preserve the inactive image only if the manifest remains valid, otherwise erase it lazily when energy is healthy.

## 5. Energy and coexistence rules

OTA starts only in `HEALTHY`, with battery >= manifest `min_battery_mv` (default 3.30 V), positive solar trend for 10 minutes, and no active flood alarm. Pause at `CONSERVE`, `CRITICAL`, radio-route loss, or alarm entry. Resume only after 30 minutes continuously healthy. Limit OTA to a configured daily airtime/energy budget and designated low-traffic windows. Sensor sampling and alarm delivery always preempt OTA.

## 6. Activation and recovery

`ACTIVATE` is a distinct signed command that names the verified campaign, expiry, and randomized reboot window. Node confirms the final hash and signature again, persists pending state, then sleeps/reboots into the inactive slot. On first boot, the image verifies hardware initialization, NVS migration, sensor/radio basic self-test, retained-state compatibility, and watchdog operation. It then marks itself valid and transmits `OTA_STATUS CONFIRMED`.

If self-test, watchdog, or boot confirmation fails, ESP-IDF rolls back to the prior confirmed image. More than three failed pending boots enters the factory recovery partition, which exposes authenticated USB commissioning/diagnostics and does not join the mesh by default. The old application is retained until the new image confirms.

## 7. Test matrix

Before release, prove signature rejection, altered chunk rejection, out-of-order and duplicate chunks, interruption at every chunk boundary, brownout during write, mesh loss/resume, old-version downgrade rejection, alarm preemption, failed self-test rollback, and recovery-partition entry. Run a staged canary campaign on representative solar nodes before fleet rollout. Capture campaign ID, software version, image hash, failure reason, and rollback count at the gateway.