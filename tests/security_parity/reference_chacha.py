#!/usr/bin/env python3
"""Pure-stdlib reference implementation of RFC 8439 (ChaCha20 + Poly1305 AEAD).

This is the *independent* reference used to generate the firmware parity
fixtures (tests/security_parity/fixtures/security_fixtures.h). It is written
directly from the RFC text using Python big integers - deliberately NOT a
port of the C++ implementation - and self-verifies against the RFC 8439 test
vectors on import:

  - section 2.3.2  ChaCha20 block function
  - section 2.4.2  ChaCha20 cipher (114-byte "sunscreen" plaintext)
  - section 2.5.2  Poly1305 MAC
  - section 2.6.2  Poly1305 one-time key generation
  - section 2.8.2  AEAD_CHACHA20_POLY1305 (with AAD)

If the reference disagrees with the RFC, every assert here fails and no
fixtures are produced.
"""

import struct

# ---------------------------------------------------------------------------
# ChaCha20 (RFC 8439 sections 2.1-2.4)
# ---------------------------------------------------------------------------

_MASK32 = 0xFFFFFFFF


def _rotl(v, n):
    return ((v << n) | (v >> (32 - n))) & _MASK32


def _qr(x, a, b, c, d):
    x[a] = (x[a] + x[b]) & _MASK32
    x[d] ^= x[a]
    x[d] = _rotl(x[d], 16)
    x[c] = (x[c] + x[d]) & _MASK32
    x[b] ^= x[c]
    x[b] = _rotl(x[b], 12)
    x[a] = (x[a] + x[b]) & _MASK32
    x[d] ^= x[a]
    x[d] = _rotl(x[d], 8)
    x[c] = (x[c] + x[d]) & _MASK32
    x[b] ^= x[c]
    x[b] = _rotl(x[b], 7)


def chacha20_block(key, counter, nonce):
    """RFC 8439 section 2.3. key: 32 bytes, nonce: 12 bytes, counter: u32."""
    state = [0x61707865, 0x3320646e, 0x79622d32, 0x6b206574]
    state += [struct.unpack_from("<I", key, i)[0] for i in range(0, 32, 4)]
    state.append(counter & _MASK32)
    state += [struct.unpack_from("<I", nonce, i)[0] for i in range(0, 12, 4)]

    x = list(state)
    for _ in range(10):
        _qr(x, 0, 4, 8, 12)
        _qr(x, 1, 5, 9, 13)
        _qr(x, 2, 6, 10, 14)
        _qr(x, 3, 7, 11, 15)
        _qr(x, 0, 5, 10, 15)
        _qr(x, 1, 6, 11, 12)
        _qr(x, 2, 7, 8, 13)
        _qr(x, 3, 4, 9, 14)

    return b"".join(struct.pack("<I", (x[i] + state[i]) & _MASK32) for i in range(16))


def chacha20_xor(key, nonce, counter, data):
    """RFC 8439 section 2.4."""
    out = bytearray()
    block = counter
    for off in range(0, len(data), 64):
        ks = chacha20_block(key, block, nonce)
        block += 1
        out += bytes(a ^ b for a, b in zip(data[off:off + 64], ks))
    return bytes(out)


# ---------------------------------------------------------------------------
# Poly1305 (RFC 8439 section 2.5)
# ---------------------------------------------------------------------------

def poly1305(msg, key):
    """RFC 8439 section 2.5. key: 32 bytes, returns 16-byte tag."""
    r = int.from_bytes(key[:16], "little") & 0x0ffffffc0ffffffc0ffffffc0fffffff
    s = int.from_bytes(key[16:32], "little")
    p = (1 << 130) - 5
    a = 0
    for i in range(0, len(msg), 16):
        n = int.from_bytes(msg[i:i + 16] + b"\x01", "little")
        a = ((a + n) * r) % p
    a = (a + s) % (1 << 128)
    return a.to_bytes(16, "little")


# ---------------------------------------------------------------------------
# AEAD (RFC 8439 section 2.8)
# ---------------------------------------------------------------------------

def aead_encrypt(key, nonce, aad, plaintext):
    """AEAD_CHACHA20_POLY1305. Returns (ciphertext, tag)."""
    otk = chacha20_block(key, 0, nonce)[:32]
    ct = chacha20_xor(key, nonce, 1, plaintext)
    mac_data = aad + b"\x00" * ((16 - len(aad) % 16) % 16)
    mac_data += ct + b"\x00" * ((16 - len(ct) % 16) % 16)
    mac_data += len(aad).to_bytes(8, "little") + len(ct).to_bytes(8, "little")
    return ct, poly1305(mac_data, otk)


# ---------------------------------------------------------------------------
# RFC 8439 test vectors (transcribed from the RFC text)
# ---------------------------------------------------------------------------

_SUNSCREEN = (
    b"Ladies and Gentlemen of the class of '99: If I could offer you only one "
    b"tip for the future, sunscreen would be it."
)
_KEY_00_1F = bytes(range(0x00, 0x20))
_KEY_80_9F = bytes(range(0x80, 0xA0))

RFC_BLOCK = dict(
    key=_KEY_00_1F,
    nonce=bytes([0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x4A, 0x00, 0x00, 0x00, 0x00]),
    counter=1,
    out=bytes.fromhex(
        "10f1e7e4d13b5915500fdd1fa32071c4"
        "c7d1f4c733c068030422aa9ac3d46c4e"
        "d2826446079faa0914c2d705d98b02a2"
        "b5129cd1de164eb9cbd083e8a2503c4e"),
)

RFC_CIPHER = dict(
    key=_KEY_00_1F,
    nonce=bytes([0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4A, 0x00, 0x00, 0x00, 0x00]),
    counter=1,
    plain=_SUNSCREEN,
    ciphertext=bytes.fromhex(
        "6e2e359a2568f98041ba0728dd0d6981"
        "e97e7aec1d4360c20a27afccfd9fae0b"
        "f91b65c5524733ab8f593dabcd62b357"
        "1639d624e65152ab8f530c359f0861d8"
        "07ca0dbf500d6a6156a38e088a22b65e"
        "52bc514d16ccf806818ce91ab7793736"
        "5af90bbf74a35be6b40b8eedf2785e42"
        "874d"),
)

RFC_POLY1305 = dict(
    key=bytes.fromhex(
        "85d6be7857556d337f4452fe42d506a8"
        "0103808afb0db2fd4abff6af4149f51b"),
    msg=b"Cryptographic Forum Research Group",
    tag=bytes.fromhex("a8061dc1305136c6c22b8baf0c0127a9"),
)

RFC_KEYGEN = dict(
    key=_KEY_80_9F,
    nonce=bytes([0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07]),
    otk=bytes.fromhex(
        "8ad5a08b905f81cc815040274ab29471"
        "a833b637e3fd0da508dbb8e2fdd1a646"),
)

RFC_AEAD = dict(
    key=_KEY_80_9F,
    nonce=bytes([0x07, 0x00, 0x00, 0x00, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47]),
    aad=bytes.fromhex("50515253c0c1c2c3c4c5c6c7"),
    plain=_SUNSCREEN,
    ciphertext=bytes.fromhex(
        "d31a8d34648e60db7b86afbc53ef7ec2"
        "a4aded51296e08fea9e2b5a736ee62d6"
        "3dbea45e8ca9671282fafb69da92728b"
        "1a71de0a9e060b2905d6a5b67ecd3b36"
        "92ddbd7f2d778b8c9803aee328091b58"
        "fab324e4fad675945585808b4831d7bc"
        "3ff4def08e4b7a9de576d26586cec64b"
        "6116"),
    tag=bytes.fromhex("1ae10b594f09e26a7e902ecbd0600691"),
)


def _verify():
    got = chacha20_block(RFC_BLOCK["key"], RFC_BLOCK["counter"], RFC_BLOCK["nonce"])
    assert got == RFC_BLOCK["out"], "RFC 8439 2.3.2 block vector mismatch"
    got = chacha20_xor(RFC_CIPHER["key"], RFC_CIPHER["nonce"], RFC_CIPHER["counter"],
                       RFC_CIPHER["plain"])
    assert got == RFC_CIPHER["ciphertext"], "RFC 8439 2.4.2 cipher vector mismatch"
    got = poly1305(RFC_POLY1305["msg"], RFC_POLY1305["key"])
    assert got == RFC_POLY1305["tag"], "RFC 8439 2.5.2 Poly1305 vector mismatch"
    got = chacha20_block(RFC_KEYGEN["key"], 0, RFC_KEYGEN["nonce"])[:32]
    assert got == RFC_KEYGEN["otk"], "RFC 8439 2.6.2 key-gen vector mismatch"
    ct, tag = aead_encrypt(RFC_AEAD["key"], RFC_AEAD["nonce"], RFC_AEAD["aad"],
                           RFC_AEAD["plain"])
    assert ct == RFC_AEAD["ciphertext"], "RFC 8439 2.8.2 AEAD ciphertext mismatch"
    assert tag == RFC_AEAD["tag"], "RFC 8439 2.8.2 AEAD tag mismatch"


_verify()

if __name__ == "__main__":
    print("reference_chacha.py: all RFC 8439 vectors verified (block, cipher, "
          "poly1305, keygen, AEAD).")
