# Security parity: simulation/reference ↔ firmware

Proves that the firmware ChaCha20-Poly1305 primitive is byte-for-byte
identical to an independent, RFC 8439-verified reference:

```
RFC 8439 (authoritative test vectors)
   │  verified in
   ▼
tests/security_parity/reference_chacha.py   (pure-stdlib Python, written
   │   from the RFC text, NOT a port of the C++ code)
   ▼  generate_fixtures.py (deterministic)
tests/security_parity/fixtures/security_fixtures.h
   │  replayed by
   ▼
firmware/test/test_native.cpp → crypto::aead_encrypt / aead_decrypt /
crypto::chacha20_block / crypto::poly1305_mac  ==  expected bytes
```

## Contents

| File | Role |
| --- | --- |
| `reference_chacha.py` | Independent Python implementation of RFC 8439 (ChaCha20, Poly1305, AEAD). Self-verifies against the RFC test vectors on import: block function (§2.3.2), cipher (§2.4.2), Poly1305 (§2.5.2), key generation (§2.6.2), AEAD (§2.8.2). |
| `generate_fixtures.py` | Emits `fixtures/security_fixtures.h`: 3 RFC vectors + 36 deterministic differential AEAD cases (boundary plaintext lengths 0–256 B, AAD lengths 0/12/64 B; bytes from a seeded xorshift, no crypto RNG). Byte-deterministic. |
| `fixtures/security_fixtures.h` | The committed fixture table (generated; do not hand-edit). |
| `run_parity.py` | Executable gate: (1) regenerates the fixtures and requires byte-identical output (drift check), (2) runs the native Unity suite, which replays the fixtures through the firmware crypto. Exit 0 = PASS. |

## Running

```bash
# from the repository root
.venv/Scripts/python.exe tests/security_parity/run_parity.py
```

The firmware replay is also part of the native suite
(`firmware/test/run_native_msvc.bat` → `test_security_*` cases).

## Scope and honesty

- The parity covers the **crypto primitive** (RFC 8439), not the whole mesh
  protocol — the mesh framing/JSON layer is covered by the integration tests
  in `firmware/test/test_native.cpp`.
- The Python reference is intentionally a second, independent implementation
  (big-integer arithmetic) anchored to the same RFC vectors, so firmware and
  reference agreeing is evidence, not circularity.
- The RFC vectors are transcribed from rfc-editor.org/rfc/rfc8439.txt and are
  the authoritative anchor for both sides.
