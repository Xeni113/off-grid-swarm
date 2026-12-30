#!/usr/bin/env python3
"""Build and flash an ESP32 PlatformIO environment, optionally starting monitor."""

import argparse
import os
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
ENVIRONMENTS = ("buoy_01", "buoy_02", "anchor_01", "gateway", "buoy_sim")
USB_IDS = {(0x10C4, 0xEA60), (0x1A86, 0x7523), (0x1A86, 0x55D4)}


def pio_executable():
    for folder in (".venv", ".venv-1"):
        candidate = ROOT / folder / "Scripts" / "pio.exe"
        if candidate.is_file():
            return candidate
    raise FileNotFoundError("PlatformIO not found in .venv or .venv-1; install project dependencies first.")


def detect_ports():
    try:
        from serial.tools import list_ports
    except ImportError as exc:
        raise RuntimeError("pyserial is required for automatic port detection; use --port COMx or install pyserial.") from exc
    ports = list(list_ports.comports())
    return [port for port in ports if (port.vid, port.pid) in USB_IDS or
            any(name in (port.description or "").lower() for name in ("cp210", "ch340", "ch910"))]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("environment", choices=ENVIRONMENTS)
    parser.add_argument("--port", help="Serial port; auto-detect when exactly one supported USB serial adapter is present")
    parser.add_argument("--monitor", action="store_true", help="Start a 115200 baud monitor after flashing")
    args = parser.parse_args()

    try:
        pio = pio_executable()
        port = args.port
        if not port:
            found = detect_ports()
            if len(found) != 1:
                listing = ", ".join(f"{p.device} ({p.description})" for p in found) or "none"
                raise RuntimeError(f"Expected exactly one ESP32 USB serial adapter; found {listing}. Pass --port COMx.")
            port = found[0].device
        env = os.environ.copy()
        env["PLATFORMIO_OFFLINE"] = "true"
        commands = [
            [str(pio), "run", "-e", args.environment],
            [str(pio), "run", "-e", args.environment, "-t", "upload", "--upload-port", port],
        ]
        for command in commands:
            result = subprocess.run(command, cwd=ROOT, env=env, check=False)
            if result.returncode:
                return result.returncode
        if args.monitor:
            return subprocess.call([str(pio), "device", "monitor", "--port", port, "--baud", "115200"],
                                   cwd=ROOT, env=env)
        print(f"[FLASH] {args.environment} uploaded to {port}.")
        return 0
    except (FileNotFoundError, RuntimeError) as exc:
        print(f"[FLASH] ERROR: {exc}", file=sys.stderr)
        return 2
    except KeyboardInterrupt:
        return 130


if __name__ == "__main__":
    raise SystemExit(main())
