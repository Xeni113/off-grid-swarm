#ifndef CRYPTO_CHACHA20POLY1305_H
#define CRYPTO_CHACHA20POLY1305_H

// ---------------------------------------------------------------------------
// RFC 8439 ChaCha20-Poly1305 AEAD (AEAD_CHACHA20_POLY1305).
//
// Self-contained, portable C++17 implementation used on BOTH the ESP32-WROOM-32
// target and the native host test build (identical code path in tests and
// production). Fixed buffers only - no heap, no dynamic allocation anywhere
// in the crypto hot path.
//
// Correctness is anchored to the RFC 8439 test vectors (section 2.3.2 block
// function, 2.4.2 cipher, 2.5.2 Poly1305 MAC, 2.6.2 key generation, 2.8.2
// AEAD) which are replayed against this code in the native test suite, and
// to a Python reference implementation cross-checked differentially
// (tests/security_parity/). See docs/MESH_SECURITY_REPORT.md.
//
// Security properties implemented per the RFC:
//  - tag comparison is constant time (section 4: MUST NOT use memcmp)
//  - the full 16-byte tag is always verified; truncation is rejected
//  - decryption is authenticated: plaintext is only released after the tag
//    verifies (no fail-open)
// ---------------------------------------------------------------------------

#include <cstddef>
#include <cstdint>

namespace crypto {

constexpr size_t CHACHA_KEY_LEN   = 32;  // 256-bit key
constexpr size_t CHACHA_NONCE_LEN = 12;  // 96-bit nonce (RFC 8439 N_MIN=N_MAX=12)
constexpr size_t CHACHA_BLOCK_LEN = 64;
constexpr size_t POLY1305_KEY_LEN = 32;
constexpr size_t POLY1305_TAG_LEN = 16;

// RFC 8439 section 2.3: the ChaCha20 block function.
// Serializes one 64-byte keystream block for (key, counter, nonce).
void chacha20_block(const uint8_t key[CHACHA_KEY_LEN], uint32_t counter,
                    const uint8_t nonce[CHACHA_NONCE_LEN], uint8_t out[CHACHA_BLOCK_LEN]);

// RFC 8439 section 2.4: ChaCha20 stream cipher.
// out must hold len bytes; in == out is allowed (in-place).
void chacha20_xor(const uint8_t key[CHACHA_KEY_LEN],
                  const uint8_t nonce[CHACHA_NONCE_LEN], uint32_t initialCounter,
                  const uint8_t* in, size_t len, uint8_t* out);

// RFC 8439 section 2.5: Poly1305 one-time authenticator.
// msg may be any length (including zero); tag receives 16 bytes.
void poly1305_mac(const uint8_t* msg, size_t msgLen,
                  const uint8_t key[POLY1305_KEY_LEN], uint8_t tag[POLY1305_TAG_LEN]);

// RFC 8439 section 2.8: AEAD_CHACHA20_POLY1305.
//
// aead_encrypt: writes plainLen bytes of ciphertext followed by the 16-byte
// tag into out (out must hold plainLen + 16).
void aead_encrypt(const uint8_t key[CHACHA_KEY_LEN],
                  const uint8_t nonce[CHACHA_NONCE_LEN],
                  const uint8_t* aad, size_t aadLen,
                  const uint8_t* plain, size_t plainLen,
                  uint8_t* out);

// aead_decrypt: ctTag is ciphertext || tag (ctTagLen = ctLen + 16). Returns
// true and writes ctLen bytes of plaintext ONLY if the tag verifies; on
// failure the plaintext buffer is untouched and false is returned.
bool aead_decrypt(const uint8_t key[CHACHA_KEY_LEN],
                  const uint8_t nonce[CHACHA_NONCE_LEN],
                  const uint8_t* aad, size_t aadLen,
                  const uint8_t* ctTag, size_t ctTagLen,
                  uint8_t* plain, size_t plainLen);

// Constant-time comparison (RFC 8439 section 4 requires non-memcmp compare).
bool ct_compare(const uint8_t* a, const uint8_t* b, size_t n);

} // namespace crypto

#endif // CRYPTO_CHACHA20POLY1305_H
