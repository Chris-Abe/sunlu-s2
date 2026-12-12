"""Package the two PlatformIO builds with the checked SN8 images."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys

assets = Path(__file__).resolve().parent
root = assets.parent
core = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
selectors = {p.read_bytes() for p in (core / "packages").glob(
    "framework-arduinoespressif32*/tools/partitions/boot_app0.bin")}
if len(selectors) != 1:
    sys.exit("Missing or ambiguous Arduino boot selector. Use an isolated PlatformIO core.")
selector = selectors.pop()
if (root / "esp32_controller/include/local_secrets.h").exists():
    sys.exit("Build from a clean checkout without local_secrets.h")

images = {}
for name, folder in (
    ("esp32-s3-controller", "esp32_controller/.pio/build/usb"),
    ("sn8flash-esp32-s3-adapter", "sn8flash_adapter/.pio/build/esp32_s3_zero"),
):
    build = root / folder
    app = (build / "firmware.bin").read_bytes()
    prefix = bytearray(b"\xff" * 0x10000)
    for start, end, data in (
        (0, 0x8000, (build / "bootloader.bin").read_bytes()),
        (0x8000, 0xe000, (build / "partitions.bin").read_bytes()),
        (0xe000, 0x10000, selector),
    ):
        if not 0 < len(data) <= end - start:
            sys.exit(f"Invalid segment at {start:#x} for {name}")
        prefix[start:start + len(data)] = data
    images[name + ".bin"] = app
    images[name + "-factory.bin"] = prefix + app

for name, data in images.items():
    (assets / name).write_bytes(data)
(assets / "SHA256SUMS").write_text("".join(
    f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n"
    for p in sorted(assets.glob("*.bin"))))
subprocess.run([sys.executable, str(assets / "verify.py"), *sys.argv[1:]], check=True)
