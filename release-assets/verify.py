#!/usr/bin/env python3
"""Verify the checked firmware package and optionally its release tag."""
import hashlib
import re
import sys
from pathlib import Path


assets = Path(__file__).resolve().parent
source = assets.parent / "esp32_controller" / "src" / "controller.h"
version = re.search(r'kFirmwareVersion\[\] = "([^"]+)"', source.read_text())[1]
if len(sys.argv) > 1 and sys.argv[1] != f"v{version}":
    sys.exit(f"Release tag must be v{version}")

esp32_images = ("esp32-s3-controller", "sn8flash-esp32-s3-adapter")
expected = {f"{image}{suffix}.bin" for image in esp32_images for suffix in ("", "-factory")}
expected.update(("sn8f5703a-executor.bin", "sn8f5703a-safe.bin"))
checksums = {name: checksum for checksum, name in
             (line.split() for line in (assets / "SHA256SUMS").read_text().splitlines())}
if set(checksums) != expected or {path.name for path in assets.glob("*.bin")} != expected:
    sys.exit("Firmware asset list is incomplete or contains unexpected binaries")

for name, checksum in checksums.items():
    if hashlib.sha256((assets / name).read_bytes()).hexdigest() != checksum:
        sys.exit(f"Checksum mismatch: {name}")

for image in esp32_images:
    app = (assets / f"{image}.bin").read_bytes()
    factory = (assets / f"{image}-factory.bin").read_bytes()
    home = Path.home()
    if home != home.parent and (str(home) + "/").encode() in factory:
        sys.exit(f"Local home directory embedded in {image}")
    if factory[0x10000:] != app:
        sys.exit(f"Factory image does not contain its matching application: {image}")
    if app[0] != 0xE9 or factory[0] != 0xE9 or factory[0x8000:0x8002] != b"\xaa\x50":
        sys.exit(f"Invalid application, bootloader, or partition table: {image}")
    if image == "esp32-s3-controller":
        markers = (version.encode() + b"\0", b"session_storage", b"integral_duty")
        if any(marker not in app for marker in markers):
            sys.exit("Controller application does not match the plain-PI session-storage release")

print(f"Verified all six firmware assets for v{version}")
