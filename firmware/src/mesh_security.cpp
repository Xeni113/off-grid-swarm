#include "mesh_security.h"

#include <cstring>

// ---------------------------------------------------------------------------
// MeshSecurityManager implementation.
// ---------------------------------------------------------------------------

namespace {

inline void store32be(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)((v >> 16) & 0xFF);
    p[2] = (uint8_t)((v >> 8) & 0xFF);
    p[3] = (uint8_t)(v & 0xFF);
}

} // namespace

void MeshSecurityManager::configure(const uint8_t key[KEY_LEN], uint32_t netId, bool enabled) {
    std::memcpy(_key, key, KEY_LEN);
    _netId = netId;
    _enabled = enabled;
    resetStats();
}

void MeshSecurityManager::setNodeId(const std::string& nodeId) {
    const size_t n = nodeId.length() < 16 ? nodeId.length() : 16;
    std::memcpy(_ownNodeId, nodeId.c_str(), n);
    _ownNodeId[n] = '\0';
}

void MeshSecurityManager::resetStats() {
    _authFailures = 0;
    _replayRejects = 0;
    _sealed = 0;
    _opened = 0;
}

uint32_t MeshSecurityManager::hashNodeId(const char* id) {
    // FNV-1a-32 (non-cryptographic; used only to compress the node ID into
    // the nonce. Collision caveat documented in docs/MESH_SECURITY_REPORT.md).
    uint32_t h = 2166136261u;
    while (id && *id) {
        h ^= (uint8_t)*id++;
        h *= 16777619u;
    }
    return h;
}

void MeshSecurityManager::buildDataNonce(uint32_t netId, const std::string& originId,
                                         uint16_t seq, uint8_t nonce[NONCE_LEN]) {
    store32be(nonce + 0, netId);
    store32be(nonce + 4, hashNodeId(originId.c_str()));
    store32be(nonce + 8, (uint32_t)seq);
}

void MeshSecurityManager::buildDataAad(const std::string& originId, uint16_t seq,
                                       uint8_t aad[MAX_AAD], size_t& aadLen) {
    const size_t idLen = originId.length() < 16 ? originId.length() : 16;
    aad[0] = 0x01; // data-frame domain separation
    aad[1] = (uint8_t)idLen;
    std::memcpy(aad + 2, originId.c_str(), idLen);
    store32be(aad + 2 + idLen, (uint32_t)seq);
    aadLen = 2 + idLen + 4;
}

void MeshSecurityManager::buildCmdNonce(uint32_t netId, const std::string& target,
                                        uint32_t cmdNonce, uint8_t nonce[NONCE_LEN]) {
    store32be(nonce + 0, netId);
    store32be(nonce + 4, hashNodeId(target.c_str()));
    store32be(nonce + 8, cmdNonce);
}

void MeshSecurityManager::buildCmdAad(const std::string& target, uint32_t cmdNonce,
                                      uint8_t aad[MAX_AAD], size_t& aadLen) {
    const size_t tLen = target.length() < 16 ? target.length() : 16;
    aad[0] = 0x02; // command-frame domain separation
    aad[1] = (uint8_t)tLen;
    std::memcpy(aad + 2, target.c_str(), tLen);
    store32be(aad + 2 + tLen, cmdNonce);
    aadLen = 2 + tLen + 4;
}

bool MeshSecurityManager::sealData(const std::string& originId, uint16_t seq,
                                   const uint8_t* plain, size_t plainLen,
                                   std::string& ctB64Out) {
    if (!_enabled) return false;
    if (plainLen > MAX_PLAIN) return false;

    uint8_t nonce[NONCE_LEN];
    buildDataNonce(_netId, originId, seq, nonce);

    uint8_t aad[MAX_AAD];
    size_t aadLen = 0;
    buildDataAad(originId, seq, aad, aadLen);

    uint8_t ct[MAX_CT];
    crypto::aead_encrypt(_key, nonce, aad, aadLen, plain, plainLen, ct);

    char b64[MAX_CT_B64 + 1];
    const size_t b64Len = crypto::base64Encode(ct, plainLen + TAG_LEN, b64, sizeof(b64));
    if (b64Len == 0) return false;

    ctB64Out.assign(b64, b64Len);
    ++_sealed;
    return true;
}

bool MeshSecurityManager::openData(const std::string& originId, uint16_t seq,
                                   const std::string& ctB64, bool isRetry,
                                   std::string& plainOut) {
    if (!_enabled) return false;
    if (ctB64.length() > MAX_CT_B64) return false;

    uint8_t ct[MAX_CT];
    const size_t ctTagLen = crypto::base64Decode(ctB64.c_str(), ctB64.length(), ct, sizeof(ct));
    if (ctTagLen == (size_t)-1 || ctTagLen < TAG_LEN) return false;
    const size_t plainLen = ctTagLen - TAG_LEN;
    if (plainLen > MAX_PLAIN) return false;

    uint8_t nonce[NONCE_LEN];
    buildDataNonce(_netId, originId, seq, nonce);

    uint8_t aad[MAX_AAD];
    size_t aadLen = 0;
    buildDataAad(originId, seq, aad, aadLen);

    // Verify the tag BEFORE any replay bookkeeping or plaintext release.
    uint8_t plain[MAX_PLAIN];
    if (!crypto::aead_decrypt(_key, nonce, aad, aadLen, ct, ctTagLen, plain, plainLen)) {
        ++_authFailures;
        return false;
    }

    // Replay window (per origin, after authentication).
    OriginCounter* entry = nullptr;
    for (size_t i = 0; i < _lastSeenCount; ++i) {
        if (std::strcmp(_lastSeen[i].nodeId, originId.c_str()) == 0) {
            entry = &_lastSeen[i];
            break;
        }
    }
    if (entry) {
        if (seq < entry->seq) {
            ++_replayRejects;
            return false;
        }
        if (seq == entry->seq && !isRetry) {
            // Identical retransmission is only accepted under the mesh's
            // explicit failover-retry semantics (isRetry flag).
            ++_replayRejects;
            return false;
        }
        entry->seq = seq;
    } else {
        if (_lastSeenCount < MAX_ORIGINS) {
            entry = &_lastSeen[_lastSeenCount++];
        } else {
            entry = &_lastSeen[_lastSeenIndex]; // evict oldest
        }
        const size_t n = originId.length() < 16 ? originId.length() : 16;
        std::memcpy(entry->nodeId, originId.c_str(), n);
        entry->nodeId[n] = '\0';
        entry->seq = seq;
        _lastSeenIndex = (_lastSeenIndex + 1) % MAX_ORIGINS;
    }

    plainOut.assign((const char*)plain, plainLen);
    ++_opened;
    return true;
}

bool MeshSecurityManager::sealCommand(const CommandPacket& cmd, std::string& envOut) {
    if (!_enabled) return false;

    // Inner plaintext: the canonical command JSON (same schema as the legacy
    // clear command frame), produced via the packet codec.
    String innerJson;
    if (!PacketManager::serializeCommand(cmd, innerJson)) return false;
    if (innerJson.length() > MAX_PLAIN) return false;

    uint8_t nonce[NONCE_LEN];
    buildCmdNonce(_netId, cmd.nodeId, cmd.nonce, nonce);
    uint8_t aad[MAX_AAD];
    size_t aadLen = 0;
    buildCmdAad(cmd.nodeId, cmd.nonce, aad, aadLen);

    uint8_t ct[MAX_CT];
    crypto::aead_encrypt(_key, nonce, aad, aadLen,
                         (const uint8_t*)innerJson.c_str(), innerJson.length(), ct);

    char b64[MAX_CT_B64 + 1];
    const size_t b64Len = crypto::base64Encode(ct, innerJson.length() + TAG_LEN, b64, sizeof(b64));
    if (b64Len == 0) return false;

    // Envelope: target + nonce stay clear (addressing + nonce reconstruction).
    JsonDocument doc;
    doc["tgt"] = cmd.nodeId.c_str();
    doc["nonce"] = cmd.nonce;
    doc["ct"] = b64;
    serializeJson(doc, envOut);
    ++_sealed;
    return true;
}

bool MeshSecurityManager::openCommand(const std::string& envJson, CommandPacket& out) {
    if (!_enabled) return false;

    JsonDocument doc;
    if (deserializeJson(doc, envJson.c_str())) return false;
    if (!doc["tgt"].is<const char*>() || !doc["ct"].is<const char*>()) {
        return false;
    }
    const std::string tgt = doc["tgt"].as<std::string>();
    // Absent/invalid nonce coalesces to 0 and is then rejected by the
    // strictly-monotonic replay check (never fail-open).
    const uint32_t cmdNonce = doc["nonce"].as<uint32_t>();
    const std::string ctB64 = doc["ct"].as<std::string>();

    // Addressing: only this node or a broadcast target is consumed here.
    if (tgt != _ownNodeId && tgt != "*") return false;

    if (ctB64.length() > MAX_CT_B64) return false;
    uint8_t ct[MAX_CT];
    const size_t ctTagLen = crypto::base64Decode(ctB64.c_str(), ctB64.length(), ct, sizeof(ct));
    if (ctTagLen == (size_t)-1 || ctTagLen < TAG_LEN) return false;
    const size_t plainLen = ctTagLen - TAG_LEN;
    if (plainLen > MAX_PLAIN) return false;

    uint8_t nonce[NONCE_LEN];
    buildCmdNonce(_netId, tgt, cmdNonce, nonce);
    uint8_t aad[MAX_AAD];
    size_t aadLen = 0;
    buildCmdAad(tgt, cmdNonce, aad, aadLen);

    uint8_t plain[MAX_PLAIN];
    if (!crypto::aead_decrypt(_key, nonce, aad, aadLen, ct, ctTagLen, plain, plainLen)) {
        ++_authFailures;
        return false;
    }

    // Command replay: strictly monotonic nonce per target node.
    if (cmdNonce <= _lastCmdNonce) {
        ++_replayRejects;
        return false;
    }
    _lastCmdNonce = cmdNonce;

    const std::string inner((const char*)plain, plainLen);
    if (!PacketManager::deserializeCommand(String(inner.c_str()), out)) {
        ++_authFailures;
        return false;
    }
    ++_opened;
    return true;
}
