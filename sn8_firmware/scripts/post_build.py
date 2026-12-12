"""Create a fixed-size SN8 main-ROM image after PlatformIO links the IHX file."""

from __future__ import annotations

import hashlib
import json
from pathlib import Path

Import("env")

FLASH_SIZE = 8192
PRESERVED_TAIL_START = 0x1FC0
EXPECTED_TAIL_SHA256 = (
    "9a7292107027f04ce30dfa2a8fcc9d4bfd6e829ae6fd25166bdbd13601fc9495"
)


def parse_intel_hex(path: Path) -> bytearray:
    image = bytearray([0xFF] * FLASH_SIZE)
    upper_address = 0

    for line_number, raw_line in enumerate(path.read_text().splitlines(), start=1):
        line = raw_line.strip()
        if not line:
            continue
        if not line.startswith(":"):
            raise ValueError(f"{path}:{line_number}: not an Intel HEX record")

        record = bytes.fromhex(line[1:])
        if len(record) < 5 or (sum(record) & 0xFF) != 0:
            raise ValueError(f"{path}:{line_number}: invalid Intel HEX record")

        count = record[0]
        address = (record[1] << 8) | record[2]
        record_type = record[3]
        data = record[4:-1]
        if len(data) != count:
            raise ValueError(f"{path}:{line_number}: invalid record length")

        if record_type == 0x00:
            absolute = upper_address + address
            end = absolute + count
            if absolute < 0 or end > FLASH_SIZE:
                raise ValueError(f"linked code exceeds the 8 KiB main-ROM window: 0x{absolute:04X}")
            if end > PRESERVED_TAIL_START:
                raise ValueError("linked code overlaps the preserved stock settings/options tail")
            image[absolute:end] = data
        elif record_type == 0x01:
            break
        elif record_type == 0x04:
            if count != 2:
                raise ValueError(f"{path}:{line_number}: invalid extended address record")
            upper_address = ((data[0] << 8) | data[1]) << 16

    return image


def build_binary(source, target, env):
    project_dir = Path(env.subst("$PROJECT_DIR"))
    build_dir = Path(env.subst("$BUILD_DIR"))
    program_name = env.subst("$PROGNAME")
    ihx_path = build_dir / f"{program_name}.hex"
    if not ihx_path.exists():
        ihx_path = build_dir / f"{program_name}.ihx"
    if not ihx_path.exists():
        raise FileNotFoundError("PlatformIO did not produce firmware.hex or firmware.ihx")

    tail_path = project_dir / "preserved_tail.bin"
    tail = tail_path.read_bytes()
    tail_sha = hashlib.sha256(tail).hexdigest()
    if len(tail) != FLASH_SIZE - PRESERVED_TAIL_START or tail_sha != EXPECTED_TAIL_SHA256:
        raise ValueError("refusing to merge an unverified settings/options tail")

    image = parse_intel_hex(ihx_path)
    image[PRESERVED_TAIL_START:] = tail

    binary_path = build_dir / f"{program_name}.bin"
    binary_path.write_bytes(image)

    profile = env.subst("$PIOENV")
    heater_enabled = profile in ("sn8f5703a_full", "sn8f5703a_executor")
    flash_write_enabled = profile == "sn8f5703a_full"
    warning = (
        "ESP EXECUTOR IMAGE - HEATER COMMAND PATH ENABLED - REQUIRES C3 HEARTBEAT"
        if profile == "sn8f5703a_executor"
        else "FULL HEATER IMAGE - NOT HARDWARE VALIDATED - DO NOT FLASH"
        if profile == "sn8f5703a_full"
        else "SAFE TEST IMAGE - HEATER COMPILED OUT - FLASH ONLY WITH TEST PLAN"
    )
    manifest = {
        "warning": warning,
        "profile": profile,
        "image": binary_path.name,
        "size": len(image),
        "sha256": hashlib.sha256(image).hexdigest(),
        "source_ihx": ihx_path.name,
        "preserved_tail_sha256": tail_sha,
        "preserved_stock_range": "0x1FC0..0x1FFF",
        "hidden_boot_bank_modified": False,
        "heater_output_enabled": heater_enabled,
        "flash_write_enabled": flash_write_enabled,
        "esp_executor_mode": profile == "sn8f5703a_executor",
    }
    (build_dir / "firmware-manifest.json").write_text(
        json.dumps(manifest, indent=2) + "\n"
    )
    print(f"Created {binary_path} ({len(image)} bytes; stock tail preserved)")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.hex", build_binary)
env.AddPostAction("$BUILD_DIR/${PROGNAME}.ihx", build_binary)
