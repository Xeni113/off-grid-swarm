#ifndef CRYPTO_BASE64_H
#define CRYPTO_BASE64_H

// Minimal RFC 4648 base64 (alphabet, '=' padding) for the encrypted mesh
// payload field. Fixed-buffer, no heap, strict decoder (rejects non-alphabet
// characters and misplaced padding so a corrupted frame cannot smuggle bytes).

#include <cstddef>
#include <cstdint>

namespace crypto {

inline const char* kBase64Alphabet =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

inline size_t base64EncodeLen(size_t n) { return ((n + 2) / 3) * 4; }

// Encodes n bytes into out (must hold >= base64EncodeLen(n) + 1). Returns
// the number of characters written (not including the NUL terminator).
inline size_t base64Encode(const uint8_t* in, size_t n, char* out, size_t outCap) {
    const size_t needed = base64EncodeLen(n) + 1;
    if (outCap < needed) return 0;

    size_t o = 0;
    size_t i = 0;
    for (; i + 3 <= n; i += 3) {
        const uint32_t v = ((uint32_t)in[i] << 16) | ((uint32_t)in[i + 1] << 8) | in[i + 2];
        out[o++] = kBase64Alphabet[(v >> 18) & 0x3F];
        out[o++] = kBase64Alphabet[(v >> 12) & 0x3F];
        out[o++] = kBase64Alphabet[(v >> 6) & 0x3F];
        out[o++] = kBase64Alphabet[v & 0x3F];
    }
    const size_t rem = n - i;
    if (rem == 1) {
        const uint32_t v = (uint32_t)in[i] << 16;
        out[o++] = kBase64Alphabet[(v >> 18) & 0x3F];
        out[o++] = kBase64Alphabet[(v >> 12) & 0x3F];
        out[o++] = '=';
        out[o++] = '=';
    } else if (rem == 2) {
        const uint32_t v = ((uint32_t)in[i] << 16) | ((uint32_t)in[i + 1] << 8);
        out[o++] = kBase64Alphabet[(v >> 18) & 0x3F];
        out[o++] = kBase64Alphabet[(v >> 12) & 0x3F];
        out[o++] = kBase64Alphabet[(v >> 6) & 0x3F];
        out[o++] = '=';
    }
    out[o] = '\0';
    return o;
}

// Decodes a base64 string (inLen characters, may include up to two trailing
// '='). Writes at most outCap bytes into out. Returns the decoded length, or
// (size_t)-1 on any invalid character / misplaced padding / buffer overflow.
inline size_t base64Decode(const char* in, size_t inLen, uint8_t* out, size_t outCap) {
    auto val = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    };

    if (inLen % 4 != 0) return (size_t)-1;
    if (inLen == 0) return 0;

    size_t pad = 0;
    if (in[inLen - 1] == '=') pad++;
    if (inLen >= 2 && in[inLen - 2] == '=') pad++;
    if (pad > 2) return (size_t)-1;

    const size_t outLen = (inLen / 4) * 3 - pad;
    if (outLen > outCap) return (size_t)-1;

    size_t o = 0;
    for (size_t i = 0; i < inLen; i += 4) {
        const bool last = (i + 4 == inLen);
        const int a = val(in[i]);
        const int b = val(in[i + 1]);
        const int c = (last && pad >= 2) ? 0 : val(in[i + 2]);
        const int d = (last && pad >= 1) ? 0 : val(in[i + 3]);
        if (a < 0 || b < 0 || c < 0 || d < 0) return (size_t)-1;
        // Reject non-padding '=' in non-final groups.
        if (!last && (in[i + 2] == '=' || in[i + 3] == '=')) return (size_t)-1;
        // Reject '=' followed by non-'='.
        if (last && pad >= 1 && in[i + 3] != '=') return (size_t)-1;
        if (last && pad >= 2 && (in[i + 2] != '=' || in[i + 3] != '=')) return (size_t)-1;

        const uint32_t v = ((uint32_t)a << 18) | ((uint32_t)b << 12) | ((uint32_t)c << 6) | (uint32_t)d;
        out[o++] = (uint8_t)(v >> 16);
        if (o < outLen) out[o++] = (uint8_t)(v >> 8);
        if (o < outLen) out[o++] = (uint8_t)v;
    }
    return outLen;
}

} // namespace crypto

#endif // CRYPTO_BASE64_H
