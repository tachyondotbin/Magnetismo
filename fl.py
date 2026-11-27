#!/usr/bin/env python3
"""fl.py - build + upload for Arduino Uno.
    ./fl.py        build + upload
    ./fl.py -m     build + upload + monitor
    ./fl.py -b     build only
"""
import argparse, glob, shutil, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
FQBN = "arduino:avr:nano:cpu=atmega328old"
BAUD = 9600

def die(msg):
    print(f"✗ {msg}", file=sys.stderr); sys.exit(1)

def sh(cmd):
    return subprocess.run(cmd, cwd=ROOT)

def find_port():
    # original Uno = ttyACM*, CH340 clones = ttyUSB*
    ports = sorted(glob.glob("/dev/ttyACM*") + glob.glob("/dev/ttyUSB*"))
    return ports[0] if ports else None

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-m", "--monitor", action="store_true")
    ap.add_argument("-b", "--build-only", action="store_true")
    ap.add_argument("--port")
    a = ap.parse_args()

    if not shutil.which("arduino-cli"):
        die("sudo pacman -S arduino-cli")

    print("• build ...")
    if sh(["arduino-cli", "compile", "--fqbn", FQBN, str(ROOT)]).returncode:
        die("build failed")
    if a.build_only:
        return

    port = a.port or find_port()
    if not port:
        die("no port found, is the Uno plugged in?")

    print(f"• upload -> {port}")
    if sh(["arduino-cli", "upload", "-p", port, "--fqbn", FQBN, str(ROOT)]).returncode:
        die("upload failed (check the uucp group)")

    if a.monitor:
        sh(["arduino-cli", "monitor", "-p", port, "-c", f"baudrate={BAUD}"])

if __name__ == "__main__":
    main()
