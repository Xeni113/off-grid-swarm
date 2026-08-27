#ifndef MESH_SECURITY_H
#define MESH_SECURITY_H

#include "packet_manager.h"
#include "crypto/chacha20poly1305.h"
#include "crypto/base64.h"

#include <cstdint>
#include <string>

// ---------------------------------------------------------------------------
// MeshSecurityManager — authenticated encryption for all mesh traffic.
//
// Wire model (additive, backward compatible):
//   - Data frames: the telemetry object is encrypted into a base64 "ct" field;
//     routing metadata (node/seq/hops/snd/nh/rt) stays clear. ADVs (isAdv)
//     are pure routing metadata and are never encrypted.
//   - Command frames: {"tgt":<target>,"nonce":<n>,"ct":<b64>} — the inner
//     {cmd,node,nonce} JSON is encrypted; tgt/nonce stay clear for addressing
//     and nonce reconstruction.
//
// Nonce (RFC 8439 96-bit), unique per (key, origin, counter):
//   data:    netId(4B BE) || FNV-1a-32(originId)(4B BE) || seq(4B BE)
//   command: netId(4B BE) || FNV-1a-32(target)(4B BE)   || cmdNonce(4B BE)
// TX uniqueness of seq is guaranteed by the NVS-checkpointed monotonic
// sequence counter (LoRaManager::_localSeqNum, reserve-64-on-boot per
// MESH_PROTOCOL.md). See docs/MESH_SECURITY_REPORT.md for the threat model
// and the documented nodeId-hash collision caveat.
//
// AAD (binds the frame header, immutable end-to-end):
//   data:    0x01 || nodeIdLen || nodeId || seq(4B BE)
//   command: 0x02 || tgtLen   || tgt    || nonce(4B BE)
// Per-hop fields (hops/snd/nh) are intentionally NOT in the AAD: relays must
// be able to re-stamp them without breaking the origin's tag.
//
// Replay protection: per-origin last-seen seq table (bounded). seq < lastSeen
// is rejected; seq == lastSeen is accepted only for a failover retry (isRetry)
// whose tag verifies (identical retransmission). No fail-open anywhere.
// ---------------------------------------------------------------------------

class MeshSecurityManager {
public:
    static constexpr size_t KEY_LEN      = crypto::CHACHA_KEY_LEN;   // 32
    static constexpr size_t NONCE_LEN    = crypto::CHACHA_NONCE_LEN; // 12
    static constexpr size_t TAG_LEN      = crypto::POLY1305_TAG_LEN; // 16
    static constexpr size_t MAX_PLAIN    = 256;   // inner telemetry/command JSON bound
    static constexpr size_t MAX_CT       = MAX_PLAIN + TAG_LEN;
    static constexpr size_t MAX_CT_B64   = ((MAX_CT + 2) / 3) * 4;   // 364
    static constexpr size_t MAX_AAD      = 64;
    static constexpr size_t MAX_ORIGINS  = 16;    // replay table size

    void configure(const uint8_t key[KEY_LEN], uint32_t netId, bool enabled);
    void setNodeId(const std::string& nodeId);
    bool enabled() const { return _enabled; }
    uint32_t netId() const { return _netId; }

    // ---- Data frames ----
    // Seals a plaintext payload (the inner telemetry JSON) into base64
    // ciphertext||tag. Deterministic: same (key, origin, seq, plain) always
    // produces the same ct, so a failover retry re-serializes identically.
    bool sealData(const std::string& originId, uint16_t seq,
                  const uint8_t* plain, size_t plainLen, std::string& ctB64Out);
    // Opens a base64 ct, verifying the tag (AAD over origin+seq) and the
    // per-origin replay window. Returns false on any failure (no fail-open).
    bool openData(const std::string& originId, uint16_t seq,
                  const std::string& ctB64, bool isRetry, std::string& plainOut);

    // ---- Command frames ----
    // Seals a CommandPacket into the {"tgt","nonce","ct"} envelope JSON.
    bool sealCommand(const CommandPacket& cmd, std::string& envOut);
    // Opens an envelope addressed to this node ("*" accepted), verifies the
    // tag, enforces a strictly monotonic command nonce, and returns the
    // CommandPacket. Returns false when not addressed / invalid / replayed.
    bool openCommand(const std::string& envJson, CommandPacket& out);

    // ---- Nonce / AAD construction (exported for parity + tests) ----
    static uint32_t hashNodeId(const char* id); // FNV-1a-32
    static void buildDataNonce(uint32_t netId, const std::string& originId,
                               uint16_t seq, uint8_t nonce[NONCE_LEN]);
    static void buildDataAad(const std::string& originId, uint16_t seq,
                             uint8_t aad[MAX_AAD], size_t& aadLen);
    static void buildCmdNonce(uint32_t netId, const std::string& target,
                              uint32_t cmdNonce, uint8_t nonce[NONCE_LEN]);
    static void buildCmdAad(const std::string& target, uint32_t cmdNonce,
                            uint8_t aad[MAX_AAD], size_t& aadLen);

    // ---- Counters (Phase 7 measurements + diagnostics) ----
    uint32_t authFailures() const { return _authFailures; }
    uint32_t replayRejects() const { return _replayRejects; }
    uint32_t sealedFrames() const { return _sealed; }
    uint32_t openedFrames() const { return _opened; }
    void resetStats();

private:
    struct OriginCounter {
        char nodeId[17];
        uint16_t seq;
    };

    bool _enabled = false;
    uint32_t _netId = 0;
    uint8_t _key[KEY_LEN] = {0};
    char _ownNodeId[17] = "";

    // Command anti-replay: strictly monotonic per this node (target).
    uint32_t _lastCmdNonce = 0;

    // Per-origin replay window (bounded FIFO, oldest evicted).
    OriginCounter _lastSeen[MAX_ORIGINS];
    size_t _lastSeenCount = 0;
    size_t _lastSeenIndex = 0;

    uint32_t _authFailures = 0;
    uint32_t _replayRejects = 0;
    uint32_t _sealed = 0;
    uint32_t _opened = 0;
};

#endif // MESH_SECURITY_H
