#!/usr/bin/env python3
"""FADCR simulator <-> firmware parity gate (executable proof).

What this proves, in order:

1. SIM DRIFT CHECK — snapshots the committed fixtures, regenerates them from
   the simulator (simulation/fadcr.py, the source of truth) and diffs. Any
   difference means the simulator's routing behavior changed and the firmware
   has not been re-verified against it: FAIL.

2. FIRMWARE PARITY — builds and runs the native test suite, whose
   test_fadcr_parity_fixtures replays the exact same op sequences through the
   firmware router (firmware/src/fadcr_router.h) and asserts it reproduces
   every sim-computed decision (route selection, failover, expiry, ETX,
   degradation prediction, route summaries). Any mismatch: FAIL.

Same inputs -> same routing decision, across simulator and firmware.

Usage:  python tests/fadcr_parity/run_parity.py
Exit code 0 = parity holds (simulator and firmware agree).
"""
import difflib
import os
import shutil
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
GENERATOR = os.path.join(ROOT, "tests", "fadcr_parity", "generate_fixtures.py")
FIXTURES_DIR = os.path.join(ROOT, "tests", "fadcr_parity", "fixtures")
FIXTURE_HPP = os.path.join(FIXTURES_DIR, "fadcr_fixtures.hpp")
SNAPSHOT = os.path.join(FIXTURES_DIR, ".committed_snapshot.hpp")
NATIVE_BAT = os.path.join(ROOT, "firmware", "test", "run_native_msvc.bat")
PYTHON = sys.executable or "python"

failures = []


def step(name):
    print("=" * 70)
    print("STEP:", name)
    print("=" * 70)


def main():
    # 1. Sim drift check ------------------------------------------------
    step("1/2  Simulator drift check (snapshot -> regenerate -> diff)")
    if not os.path.exists(FIXTURE_HPP):
        print("  committed fixture missing; generating a fresh one")
        shutil.copy(FIXTURE_HPP, SNAPSHOT)  # no-op guard below
        # (nothing to snapshot yet; first run just creates the baseline)
        res = subprocess.run([PYTHON, GENERATOR], cwd=os.path.dirname(GENERATOR),
                             capture_output=True, text=True)
        if res.returncode != 0:
            print("  generator FAILED:\n", res.stderr)
            return 1
        print("  baseline fixture generated -> OK")
    else:
        shutil.copy(FIXTURE_HPP, SNAPSHOT)
        print("  running generator ...")
        res = subprocess.run([PYTHON, GENERATOR], cwd=os.path.dirname(GENERATOR),
                             capture_output=True, text=True)
        if res.returncode != 0:
            print("  generator FAILED:\n", res.stderr)
            failures.append("generator failed")
        else:
            print("  generator OK")
            with open(SNAPSHOT, "r", encoding="utf-8") as f:
                committed = f.read().splitlines()
            with open(FIXTURE_HPP, "r", encoding="utf-8") as f:
                regenerated = f.read().splitlines()
            diff = list(difflib.unified_diff(committed, regenerated, lineterm="",
                                             fromfile="committed",
                                             tofile="regenerated"))
            if diff:
                print("  SIM DRIFT DETECTED - the simulator's routing behavior changed:")
                print("\n".join(diff[:40]))
                print("  Regenerate deliberately and re-verify the firmware:"
                      " `python tests/fadcr_parity/generate_fixtures.py`")
                failures.append("simulator drift vs committed fixtures")
            else:
                print("  committed fixtures are byte-identical to a fresh sim run  ->  OK")

    # 2. Firmware parity ------------------------------------------------
    step("2/2  Firmware parity (native suite replays the fixtures against "
         "firmware/src/fadcr_router.h)")
    if os.name == "nt":
        cmd = [NATIVE_BAT]
        res = subprocess.run(cmd, cwd=os.path.join(ROOT, "firmware"),
                             capture_output=True, text=True, shell=True)
    else:
        cmd = [PYTHON, "-m", "platformio", "test", "-e", "native",
               "--without-uploading"]
        res = subprocess.run(cmd, cwd=os.path.join(ROOT, "firmware"),
                             capture_output=True, text=True)
    combined = (res.stdout or "") + (res.stderr or "")
    if "0 Failures" in combined and "OK" in combined:
        print("  native suite: 0 Failures  ->  firmware reproduces every "
              "sim-computed decision  ->  OK")
    else:
        print("  native suite did not report '0 Failures / OK':")
        print(combined[-3000:])
        failures.append("firmware parity: native suite failed")

    # Clean up the snapshot (kept out of the tree).
    if os.path.exists(SNAPSHOT):
        os.remove(SNAPSHOT)

    print("=" * 70)
    if failures:
        print("PARITY: FAIL")
        for f in failures:
            print("  -", f)
        return 1
    print("PARITY: PASS  (simulator FADCR == firmware FADCR)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
