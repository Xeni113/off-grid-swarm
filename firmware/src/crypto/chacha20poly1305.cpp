#include "chacha20poly1305.h"

#include <cstring>

namespace crypto {

// ---------------------------------------------------------------------------
// Helpers (little-endian loads/stores, rotates)
// ---------------------------------------------------------------------------

static inline uint32_t load32le(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline void store32le(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

static inline uint32_t rotl32(uint32_t v, unsigned n) {
    return (v << n) | (v >> (32 - n));
}

// ---------------------------------------------------------------------------
// ChaCha20 (RFC 8439 sections 2.1 - 2.4)
// ---------------------------------------------------------------------------

static inline void quarterRound(uint32_t& a, uint32_t& b, uint32_t& c, uint32_t& d) {
    a += b; d ^= a; d = rotl32(d, 16);
    c += d; b ^= c; b = rotl32(b, 12);
    a += b; d ^= a; d = rotl32(d,  8);
    c += d; b ^= c; b = rotl32(b,  7);
}

void chacha20_block(const uint8_t key[CHACHA_KEY_LEN], uint32_t counter,
                    const uint8_t nonce[CHACHA_NONCE_LEN], uint8_t out[CHACHA_BLOCK_LEN]) {
    uint32_t s[16];
    // Constants (RFC 8439 section 2.3: "expand 32-byte k").
    s[0] = 0x61707865; s[1] = 0x3320646e; s[2] = 0x79622d32; s[3] = 0x6b206574;
    // Key words 4..11, little-endian chunks.
    for (int i = 0; i < 8; ++i) s[4 + i] = load32le(key + 4 * i);
    s[12] = counter;
    s[13] = load32le(nonce + 0);
    s[14] = load32le(nonce + 4);
    s[15] = load32le(nonce + 8);

    uint32_t x[16];
    std::memcpy(x, s, sizeof(s));

    for (int round = 0; round < 10; ++round) {
        // Column round.
        quarterRound(x[0], x[4], x[8],  x[12]);
        quarterRound(x[1], x[5], x[9],  x[13]);
        quarterRound(x[2], x[6], x[10], x[14]);
        quarterRound(x[3], x[7], x[11], x[15]);
        // Diagonal round.
        quarterRound(x[0], x[5], x[10], x[15]);
        quarterRound(x[1], x[6], x[11], x[12]);
        quarterRound(x[2], x[7], x[8],  x[13]);
        quarterRound(x[3], x[4], x[9],  x[14]);
    }

    for (int i = 0; i < 16; ++i) store32le(out + 4 * i, x[i] + s[i]);
}

void chacha20_xor(const uint8_t key[CHACHA_KEY_LEN],
                  const uint8_t nonce[CHACHA_NONCE_LEN], uint32_t initialCounter,
                  const uint8_t* in, size_t len, uint8_t* out) {
    uint8_t block[CHACHA_BLOCK_LEN];
    uint32_t counter = initialCounter;
    size_t off = 0;
    while (off < len) {
        chacha20_block(key, counter++, nonce, block);
        const size_t n = (len - off < CHACHA_BLOCK_LEN) ? (len - off) : CHACHA_BLOCK_LEN;
        for (size_t i = 0; i < n; ++i) out[off + i] = in[off + i] ^ block[i];
        off += n;
    }
}

// ---------------------------------------------------------------------------
// Poly1305 (RFC 8439 section 2.5)
//
// Portable 5x26-bit limb implementation (the classic "poly1305-donna"
// structure) using only 32/64-bit arithmetic - no __int128, so it builds on
// MSVC (native host) and Xtensa GCC (ESP32-WROOM-32) alike. All limb products fit
// well inside uint64_t. Streaming interface so the AEAD MAC input (aad ||
// pad || ct || pad || lens) is processed as one contiguous message without
// allocating a concatenated buffer.
// ---------------------------------------------------------------------------

namespace {

struct Poly1305State {
    uint32_t r[5];    // clamped key limbs (raw)
    uint32_t s[5];    // s[1..4] = 5*r[1..4] (fold factors); s[0] unused
    uint32_t p[5];    // key second-half limbs (pad)
    uint32_t h[5];    // accumulator
    uint8_t  buf[16]; // partial-block buffer
    size_t   bufLen;
};

void poly1305_init(Poly1305State& st, const uint8_t key[32]) {
    // Clamp r (RFC 8439 section 2.5).
    uint8_t k[16];
    std::memcpy(k, key, 16);
    k[3] &= 15; k[7] &= 15; k[11] &= 15; k[15] &= 15;
    k[4] &= 252; k[8] &= 252; k[12] &= 252;

    st.r[0] = load32le(k + 0) & 0x3ffffff;
    st.r[1] = (load32le(k + 3) >> 2) & 0x3ffff03;
    st.r[2] = (load32le(k + 6) >> 4) & 0x3ffc0ff;
    st.r[3] = (load32le(k + 9) >> 6) & 0x3f03fff;
    st.r[4] = (load32le(k + 12) >> 8) & 0x00fffff;
    // Fold factors (donna s limbs): s[j] = 5*r[j] for j = 1..4. These appear
    // ONLY in product rows where the limb pair sums to >= 5 (i.e. >= 2^130,
    // and 2^130 = 5 (mod 2^130-5)). Row d4 has pair sums of exactly 4 and
    // MUST use the raw limbs - pre-multiplying every r limb corrupts d4
    // (caught by the RFC 2.5.2 vector).
    st.s[1] = st.r[1] * 5; st.s[2] = st.r[2] * 5;
    st.s[3] = st.r[3] * 5; st.s[4] = st.r[4] * 5;

    st.p[0] = load32le(key + 16);
    st.p[1] = load32le(key + 20);
    st.p[2] = load32le(key + 24);
    st.p[3] = load32le(key + 28);

    st.h[0] = st.h[1] = st.h[2] = st.h[3] = st.h[4] = 0;
    st.bufLen = 0;
}

// Process ONE full 16-byte message block. pad128 selects the RFC 8439 pad
// bit position (section 2.5: "add one bit beyond the number of octets"):
// 2^128 for a full 16-byte block, or 2^(8*r) for a final partial block of r
// bytes (the caller places the 0x01 pad byte at buffer position r and
// zero-pads to 16 - see the reference: n = le(msg[i..i+15] || 0x01), where
// the 0x01 lands at byte r for a short slice).
void poly1305_block(Poly1305State& st, const uint8_t* blk, bool pad128) {
    uint32_t b0 = load32le(blk + 0) & 0x3ffffff;
    uint32_t b1 = (load32le(blk + 3) >> 2) & 0x3ffffff;
    uint32_t b2 = (load32le(blk + 6) >> 4) & 0x3ffffff;
    uint32_t b3 = (load32le(blk + 9) >> 6) & 0x3ffffff;
    uint32_t b4 = (load32le(blk + 12) >> 8) & 0x3ffffff;
    if (pad128) b4 |= (1u << 24); // 2^128 pad bit (byte 16 of the 17-byte value)

    uint32_t h0 = st.h[0] + b0;
    uint32_t h1 = st.h[1] + b1;
    uint32_t h2 = st.h[2] + b2;
    uint32_t h3 = st.h[3] + b3;
    uint32_t h4 = st.h[4] + b4;

    const uint32_t r0 = st.r[0], r1 = st.r[1], r2 = st.r[2], r3 = st.r[3], r4 = st.r[4];
    const uint32_t s1 = st.s[1], s2 = st.s[2], s3 = st.s[3], s4 = st.s[4];

    // d_k = sum over i+j=k of h_i*r_j, with the x5 fold factors applied only
    // where the pair sum is >= 5 (donna scheme). Row d4 (pair sums == 4) uses
    // the raw r limbs.
    uint64_t d0 = (uint64_t)h0 * r0 + (uint64_t)h1 * s4 + (uint64_t)h2 * s3
                + (uint64_t)h3 * s2 + (uint64_t)h4 * s1;
    uint64_t d1 = (uint64_t)h0 * r1 + (uint64_t)h1 * r0 + (uint64_t)h2 * s4
                + (uint64_t)h3 * s3 + (uint64_t)h4 * s2;
    uint64_t d2 = (uint64_t)h0 * r2 + (uint64_t)h1 * r1 + (uint64_t)h2 * r0
                + (uint64_t)h3 * s4 + (uint64_t)h4 * s3;
    uint64_t d3 = (uint64_t)h0 * r3 + (uint64_t)h1 * r2 + (uint64_t)h2 * r1
                + (uint64_t)h3 * r0 + (uint64_t)h4 * s4;
    uint64_t d4 = (uint64_t)h0 * r4 + (uint64_t)h1 * r3 + (uint64_t)h2 * r2
                + (uint64_t)h3 * r1 + (uint64_t)h4 * r0;

    // Carry propagation (26-bit limbs; the d4 top bit folds via h0 += c*5,
    // 2^130 = 5 (mod p)). c can be as large as ~2^31 here, so the fold MUST
    // happen in 64-bit arithmetic: a 32-bit c*5 would wrap and corrupt the
    // accumulator for high-limb inputs (caught by the RFC 2.5.2 vector,
    // whose 34-byte message ends in a partial block).
    uint32_t c;
    c = (uint32_t)(d0 >> 26); h0 = (uint32_t)d0 & 0x3ffffff; d1 += c;
    c = (uint32_t)(d1 >> 26); h1 = (uint32_t)d1 & 0x3ffffff; d2 += c;
    c = (uint32_t)(d2 >> 26); h2 = (uint32_t)d2 & 0x3ffffff; d3 += c;
    c = (uint32_t)(d3 >> 26); h3 = (uint32_t)d3 & 0x3ffffff; d4 += c;
    c = (uint32_t)(d4 >> 26); h4 = (uint32_t)d4 & 0x3ffffff;
    {
        const uint64_t fold = (uint64_t)h0 + (uint64_t)c * 5u;
        h0 = (uint32_t)fold & 0x3ffffff;
        h1 += (uint32_t)(fold >> 26);
    }

    st.h[0] = h0; st.h[1] = h1; st.h[2] = h2; st.h[3] = h3; st.h[4] = h4;
}

void poly1305_update(Poly1305State& st, const uint8_t* data, size_t len) {
    while (len > 0) {
        const size_t n = (16 - st.bufLen < len) ? (16 - st.bufLen) : len;
        std::memcpy(st.buf + st.bufLen, data, n);
        st.bufLen += n;
        data += n;
        len -= n;
        if (st.bufLen == 16) {
            poly1305_block(st, st.buf, true);
            st.bufLen = 0;
        }
    }
}

void poly1305_finish(Poly1305State& st, uint8_t tag[16]) {
    // Flush the final partial block: the RFC pad bit sits one octet past the
    // message (2^(8*len)), followed by zero padding to 16 bytes (RFC 8439
    // section 2.5, verified against the 2.5.2 worked example where the
    // 2-byte block 0x7075 becomes 0x017075). Per the pseudocode the loop
    // runs ceil(len/16) times, so an empty message processes ZERO blocks
    // (tag = s) and a message of exact 16-byte multiples has nothing
    // buffered either.
    if (st.bufLen > 0) {
        st.buf[st.bufLen] = 1; // pad bit at 2^(8*bufLen)
        if (st.bufLen < 15) std::memset(st.buf + st.bufLen + 1, 0, 15 - st.bufLen);
        poly1305_block(st, st.buf, false);
    }

    uint32_t h0 = st.h[0], h1 = st.h[1], h2 = st.h[2], h3 = st.h[3], h4 = st.h[4];
    uint32_t c;

    // Fully carry h.
    c = h1 >> 26; h1 &= 0x3ffffff; h2 += c;
    c = h2 >> 26; h2 &= 0x3ffffff; h3 += c;
    c = h3 >> 26; h3 &= 0x3ffffff; h4 += c;
    c = h4 >> 26; h4 &= 0x3ffffff; h0 += c * 5;
    c = h0 >> 26; h0 &= 0x3ffffff; h1 += c;

    // Compute h + (-p) to select the reduced value.
    uint32_t g0 = h0 + 5; c = g0 >> 26; g0 &= 0x3ffffff;
    uint32_t g1 = h1 + c; c = g1 >> 26; g1 &= 0x3ffffff;
    uint32_t g2 = h2 + c; c = g2 >> 26; g2 &= 0x3ffffff;
    uint32_t g3 = h3 + c; c = g3 >> 26; g3 &= 0x3ffffff;
    uint32_t g4 = h4 + c - (1u << 26);

    // If g4 underflowed, h < p and we keep h; otherwise h >= p and h+p-p is
    // the reduced value (donna selection trick). g4 must be masked along with
    // the rest: in the h < p case it holds a wrapped-negative value and would
    // otherwise corrupt tag word 3.
    uint32_t mask = (g4 >> 31) - 1; // 0xFFFFFFFF when h < p
    g0 &= mask; g1 &= mask; g2 &= mask; g3 &= mask; g4 &= mask;
    mask = ~mask;
    h0 = (h0 & mask) | g0;
    h1 = (h1 & mask) | g1;
    h2 = (h2 & mask) | g2;
    h3 = (h3 & mask) | g3;
    h4 = (h4 & mask) | g4;

    // Reduce to 128 bits: pack the 26-bit limbs into 32-bit words. Bits
    // 104..127 of the tag come from h4's low 24 bits (h4<<8), so h4 must be
    // included - it is NOT simply discarded.
    uint32_t t0 = h0 | (h1 << 26);
    uint32_t t1 = (h1 >> 6) | (h2 << 20);
    uint32_t t2 = (h2 >> 12) | (h3 << 14);
    uint32_t t3 = (h3 >> 18) | (h4 << 8);

    // Add s (RFC 8439: tag = (acc + s) mod 2^128). s is a full 128-bit value
    // added modulo 2^128 - the 2^130 = 5 fold does NOT apply here, so the add
    // happens in 64-bit carries on the packed words (donna finish).
    uint64_t f = (uint64_t)t0 + st.p[0]; t0 = (uint32_t)f; f >>= 32;
    f += (uint64_t)t1 + st.p[1]; t1 = (uint32_t)f; f >>= 32;
    f += (uint64_t)t2 + st.p[2]; t2 = (uint32_t)f; f >>= 32;
    f += (uint64_t)t3 + st.p[3]; t3 = (uint32_t)f;

    store32le(tag + 0, t0);
    store32le(tag + 4, t1);
    store32le(tag + 8, t2);
    store32le(tag + 12, t3);
}

} // namespace

void poly1305_mac(const uint8_t* msg, size_t msgLen,
                  const uint8_t key[POLY1305_KEY_LEN], uint8_t tag[POLY1305_TAG_LEN]) {
    Poly1305State st;
    poly1305_init(st, key);
    poly1305_update(st, msg, msgLen);
    poly1305_finish(st, tag);
}

// ---------------------------------------------------------------------------
// AEAD_CHACHA20_POLY1305 (RFC 8439 section 2.8)
// ---------------------------------------------------------------------------

namespace {

// Runs Poly1305 over the contiguous message aad || pad16(aad) || ct ||
// pad16(ct) || len64(aad) || len64(ct) using the one-time key derived from
// chacha20_block(key, 0, nonce).
void aead_mac(const uint8_t otk[POLY1305_KEY_LEN],
              const uint8_t* aad, size_t aadLen,
              const uint8_t* ct, size_t ctLen,
              uint8_t tag[POLY1305_TAG_LEN]) {
    Poly1305State st;
    poly1305_init(st, otk);

    const uint8_t zeros[16] = {0};
    const size_t padAad = (16 - (aadLen % 16)) % 16;
    const size_t padCt  = (16 - (ctLen  % 16)) % 16;

    poly1305_update(st, aad, aadLen);
    poly1305_update(st, zeros, padAad);
    poly1305_update(st, ct, ctLen);
    poly1305_update(st, zeros, padCt);

    uint8_t lens[16];
    for (int i = 0; i < 8; ++i) lens[i] = (uint8_t)((aadLen >> (8 * i)) & 0xFF);
    for (int i = 0; i < 8; ++i) lens[8 + i] = (uint8_t)((ctLen >> (8 * i)) & 0xFF);
    poly1305_update(st, lens, 16);

    poly1305_finish(st, tag);
}

} // namespace

void aead_encrypt(const uint8_t key[CHACHA_KEY_LEN],
                  const uint8_t nonce[CHACHA_NONCE_LEN],
                  const uint8_t* aad, size_t aadLen,
                  const uint8_t* plain, size_t plainLen,
                  uint8_t* out) {
    // One-time Poly1305 key = chacha20_block(key, counter=0, nonce)[0..31].
    uint8_t block[CHACHA_BLOCK_LEN];
    uint8_t otk[POLY1305_KEY_LEN];
    chacha20_block(key, 0, nonce, block);
    std::memcpy(otk, block, POLY1305_KEY_LEN);

    // Ciphertext with block counter starting at 1.
    chacha20_xor(key, nonce, 1, plain, plainLen, out);

    // Tag over aad || pad || ct || pad || lens.
    aead_mac(otk, aad, aadLen, out, plainLen, out + plainLen);
}

bool aead_decrypt(const uint8_t key[CHACHA_KEY_LEN],
                  const uint8_t nonce[CHACHA_NONCE_LEN],
                  const uint8_t* aad, size_t aadLen,
                  const uint8_t* ctTag, size_t ctTagLen,
                  uint8_t* plain, size_t plainLen) {
    if (ctTagLen < POLY1305_TAG_LEN) return false;          // truncated: must reject
    if (ctTagLen - POLY1305_TAG_LEN != plainLen) return false;

    uint8_t block[CHACHA_BLOCK_LEN];
    uint8_t otk[POLY1305_KEY_LEN];
    chacha20_block(key, 0, nonce, block);
    std::memcpy(otk, block, POLY1305_KEY_LEN);

    uint8_t calc[POLY1305_TAG_LEN];
    aead_mac(otk, aad, aadLen, ctTag, plainLen, calc);

    // Constant-time tag comparison; plaintext is only released after verify.
    if (!ct_compare(calc, ctTag + plainLen, POLY1305_TAG_LEN)) return false;

    chacha20_xor(key, nonce, 1, ctTag, plainLen, plain);
    return true;
}

bool ct_compare(const uint8_t* a, const uint8_t* b, size_t n) {
    uint8_t diff = 0;
    for (size_t i = 0; i < n; ++i) diff |= (uint8_t)(a[i] ^ b[i]);
    return diff == 0;
}

} // namespace crypto
