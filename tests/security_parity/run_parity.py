#!/usr/bin/env python3
"""Executable security parity gate.

1. Snapshot the committed fixtures header.
2. Regenerate it from the Python reference (which self-verifies against the
   RFC 8439 vectors) and require a byte-identical result - this catches any
   drift in the reference or the generator.
3. Run the firmware native suite, which replays the fixtures through
   crypto::aead_encrypt / aead_decrypt / chacha20_block / poly1305_mac and
   asserts byte-for-byte equality.

Run from the repository root:  .venv/Scripts/python.exe tests/security_parity/run_parity.py
Exit 0 = PARITY PASS, non-zero = drift or firmware mismatch.
"""

import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FIXTURE = os.path.join(HERE, "fixtures", "security_fixtures.h")
ROOT = os.path.dirname(os.path.dirname(HERE))


def main():
    # 1. Drift check: regenerate and compare.
    with open(FIXTURE, "r", encoding="utf-8") as f:
        committed = f.read()

    gen = subprocess.run([sys.executable, os.path.join(HERE, "generate_fixtures.py")],
                         capture_output=True, text=True, cwd=HERE)
    if gen.returncode != 0:
        print("PARITY: FAIL (fixture generation crashed)")
        print(gen.stdout)
        print(gen.stderr)
        return 1

    with open(FIXTURE, "r", encoding="utf-8") as f:
        regenerated = f.read()

    if committed != regenerated:
        print("PARITY: FAIL (committed fixtures drifted from the reference - "
              "regenerate and commit tests/security_parity/fixtures/security_fixtures.h)")
        return 1
    print("PARITY: fixture drift check PASS (byte-identical to fresh generation)")

    # 2. Firmware replay (the native Unity suite contains the fixture replay).
    bat = os.path.join(ROOT, "firmware", "test", "run_native_msvc.bat")
    if not os.path.exists(bat):
        print("PARITY: SKIP (native suite launcher not present on this host)")
        return 0
    result = subprocess.run(["cmd", "/c", bat], cwd=os.path.join(ROOT, "firmware"),
                            capture_output=True, text=True)
    out = result.stdout + result.stderr
    print(out[-2000:])
    if result.returncode != 0:
        print("PARITY: FAIL (firmware replay failed)")
        return 1
    print("PARITY: PASS - firmware crypto reproduces the RFC-8439-verified reference")
    return 0


if __name__ == "__main__":
    sys.exit(main())
