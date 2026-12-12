#!/usr/bin/env python3
"""Offline structural and safety checks for both SN8 firmware profiles."""

from __future__ import annotations

import csv
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD_ROOT = ROOT / ".pio" / "build"
PRESERVED_TAIL = ROOT / "preserved_tail.bin"
SOURCE = ROOT / "src" / "main.c"
STOCK_TABLES = ROOT / "reference" / "temperature_tables.csv"
STOCK_HUMIDITY = ROOT / "reference" / "humidity_adc_table.csv"
TAIL = 0x1FC0
PROFILES = ("sn8f5703a_safe", "sn8f5703a_full", "sn8f5703a_executor")


def verify_common(profile: str, preserved_tail: bytes) -> dict:
    build = BUILD_ROOT / profile
    image = (build / "firmware.bin").read_bytes()
    manifest = json.loads((build / "firmware-manifest.json").read_text())
    listing = (build / "src" / "main.lst").read_text()
    memory = (build / "firmware.mem").read_text()
    link_map = (build / "firmware.map").read_text()

    assert len(image) == 8192, (profile, len(image))
    assert image[TAIL:] == preserved_tail, f"{profile}: preserved tail differs"
    assert image[:3] != b"\xFF\xFF\xFF", f"{profile}: erased reset vector"
    assert hashlib.sha256(image).hexdigest() == manifest["sha256"]
    assert manifest["profile"] == profile
    assert manifest["hidden_boot_bank_modified"] is False
    assert image[0x1FFB:0x2000] == bytes.fromhex("5f f7 5a a5 af")

    p1_latch = "fb" if profile == "sn8f5703a_executor" else "ff"
    startup = bytes.fromhex(
        "75 8e 70 75 e5 06 75 e6 69 75 8e 11 "
        f"75 a8 00 75 9a 00 75 80 8c 75 90 {p1_latch} 75 a0 f3"
    )
    startup_offset = image.find(startup)
    assert startup_offset >= 0, f"{profile}: safe early startup not found"
    p2_mode_offset = image.find(bytes.fromhex("75 fb 1c"), startup_offset)
    assert p2_mode_offset > startup_offset, f"{profile}: P2 mode precedes safe latch"

    main_offset = listing.index("_main:")
    main_head = listing[main_offset : main_offset + 500]
    assert "mov\t_SP,#0x7f" in main_head, f"{profile}: upper-IRAM stack not installed first"
    xram_match = re.search(
        r"EXTERNAL RAM\s+0x[0-9a-f]+\s+0x[0-9a-f]+\s+(\d+)\s+256", memory
    )
    assert xram_match, f"{profile}: XRAM allocation missing"
    xram_limit = 128 if profile == "sn8f5703a_executor" else 96
    assert int(xram_match.group(1)) <= xram_limit, f"{profile}: unexpected XRAM growth"
    assert listing.count("setb\t_HEATER_N") >= 4
    return {"manifest": manifest, "listing": listing, "link_map": link_map}


def verify_tables() -> None:
    source = SOURCE.read_text()
    match = re.search(r"temperature_thresholds_c\[61\]\s*=\s*\{(.*?)\};", source, re.S)
    assert match, "temperature table missing"
    thresholds = [int(value) for value in re.findall(r"\d+", match.group(1))]
    with STOCK_TABLES.open(newline="") as handle:
        stock_thresholds = [
            int(row["adc_threshold"])
            for row in csv.DictReader(handle)
            if row["unit"] == "C"
        ]
    assert thresholds == stock_thresholds
    assert len(thresholds) == 61
    assert all(a > b for a, b in zip(thresholds, thresholds[1:]))
    assert thresholds[0] == 3532 and thresholds[-1] == 1558

    humidity = re.search(r"humidity_thresholds\[76\]\s*=\s*\{(.*?)\};", source, re.S)
    assert humidity, "humidity table missing"
    humidity_values = [int(value) for value in re.findall(r"\d+", humidity.group(1))]
    assert len(humidity_values) == 76
    with STOCK_HUMIDITY.open(newline="") as handle:
        stock_humidity = [int(row["adc_threshold"]) for row in csv.DictReader(handle)]
    assert humidity_values == stock_humidity
    assert all(a < b for a, b in zip(humidity_values, humidity_values[1:]))
    assert humidity_values[0] == 196 and humidity_values[-1] == 3995


def verify_ui_and_timing_source() -> None:
    source = SOURCE.read_text()
    exact_glyphs = [
        0x5F, 0x06, 0x6B, 0x2F, 0x36, 0x3D, 0x7D, 0x07, 0x7F, 0x3F,
        0x77, 0x7C, 0x59, 0x6E, 0x79, 0x71, 0x5D, 0x76, 0x40, 0x0E,
        0x7A, 0x58, 0x65, 0x64, 0x6C, 0x73, 0x37, 0x60, 0x3D, 0x51,
        0x5E, 0x4C, 0x3A, 0x56, 0x3E, 0x29, 0x00,
    ]
    glyph_match = re.search(r"glyphs\[37\]\s*=\s*\{(.*?)\};", source, re.S)
    assert glyph_match, "LCD glyph table missing"
    glyph_values = [int(value, 16) for value in re.findall(r"0x([0-9A-Fa-f]+)", glyph_match.group(1))]
    assert glyph_values == exact_glyphs, "LCD glyph table differs from stock"

    assert "frame_put_time_pair(0u, time_hours);" in source
    assert "frame_put_time_pair(2u, time_minutes);" in source
    assert "frame_put_time_pair(4u, time_seconds);" in source
    assert "frame_put_two(0u, time_hours);" not in source
    assert "lcd_frame[10] = 0x04u;" in source, "standby Start icon missing"
    assert "selected_field = FIELD_NONE;" in source
    assert "system_state == STATE_RUNNING" in source
    assert "void timer2_isr(void) __interrupt(5)" in source
    assert "power_tap_window_100ms = 8u;" in source, "double-tap window missing"
    assert "if (!power_tap_pending)" in source, "double-tap arming missing"
    assert "system_state == STATE_STANDBY" in source and "hc595_write(0xFFFFu);" in source
    assert "if (++led_update_divider >= 3u)" in source, "ring animation divider missing"
    assert "close_mode || selected_field == FIELD_DURATION" in source, "duration-edit pause missing"
    buzzer_divider = re.search(r"#define\s+BUZZER_CARRIER_DIVIDER\s+(\d+)u", source)
    assert buzzer_divider, "tunable buzzer carrier divider missing"
    assert 1 <= int(buzzer_divider.group(1)) <= 32, "buzzer carrier divider outside supported range"
    assert "if (++buzzer_phase >= BUZZER_CARRIER_DIVIDER)" in source, "buzzer divider not used"
    normal_ticks = re.search(r"#define\s+BUZZER_NORMAL_ON_TICKS\s+(\d+)u", source)
    fault_ticks = re.search(r"#define\s+BUZZER_FAULT_ON_TICKS\s+(\d+)u", source)
    assert normal_ticks and int(normal_ticks.group(1)) == 7, "normal chirp must fit between process frames"
    assert fault_ticks and int(fault_ticks.group(1)) == 35, "fault burst duration changed"
    assert "buzzer_envelope_ticks = (pulse_count == BUZZER_NORMAL_PULSES)" in source, "selected envelope duration not used"
    assert "pulse_count == BUZZER_NORMAL_PULSES" in source, "normal/fault envelope selection missing"
    assert "buzzer_envelope_ticks = BUZZER_FAULT_ON_TICKS;" in source, "repeated fault duration changed"
    assert "FIELD_TIMEOUT_SECONDS       12u" in source, "selection timeout missing"
    assert "BACKLIGHT_TIMEOUT_SECONDS   45u" in source, "backlight timeout missing"
    assert "if (selected_field == FIELD_NONE) selected_field = FIELD_UNITS;" in source, "SET must start at PV/unit"
    assert "filtered_temperature_adc" in source, "ADC low-pass filter missing"
    assert "TEMP_DISPLAY_STABLE_SAMPLES" in source, "display stability filter missing"
    assert "Never let display filtering delay the absolute over-temperature trip" in source
    assert "else if (target_reached)" in source and "hc595_write(0x0000u);" in source
    assert "BUZZER_NORMAL_PULSES        1u" in source, "recovered single-burst touch feedback missing"


def verify_esp_link_source() -> None:
    source = SOURCE.read_text()
    header = (ROOT / "include" / "sn8f5703a.h").read_text()
    assert "SPI_CS;      /* P0.2/INT1, SOP24 pin 4 <- ESP GPIO10" in header
    assert "SPI_CLOCK;   /* P0.3, SOP24 pin 5 <- ESP GPIO11" in header
    assert "P1.2, SOP24 pin 12 -> ESP32-S3 GPIO12 (UART TX / SPI MISO)" in header
    assert "P1.7, SOP24 pin 17 <- ESP32-S3 GPIO13 (UART RX / SPI MOSI)" in header
    assert "__sfr __at (0x8F) PEDGE;" in header
    assert "__sbit __at (0xAA) EX1;" in header
    assert "P0M = 0xF3u;" in source, "executor CS and CLK must be inputs"
    assert "P0UR = 0xF7u;" in source, "CLK pull-up must be disabled"
    assert "P1UR = 0x7Fu;" in source, "MOSI pull-up must be disabled"
    assert "P1CON = 0x00u;" in source, "P1.7 must be a digital UART input"
    assert "ESP_LINK_TX = 0;" in source, "SPI MISO must idle low"
    # The two standalone profiles deliberately retain their proven UART-v1 path.
    assert "#define LINK_BIT_TICKS      139u" in source
    assert "TMOD = (TMOD & 0x0Fu) | 0x20u" in source, "Timer-1 UART cadence missing"
    assert "LINK_SYNC_REQUEST" in source and "LINK_SYNC_RESPONSE" in source
    for command in (
        "LINK_CMD_STATUS", "LINK_CMD_START", "LINK_CMD_STOP",
        "LINK_CMD_SET_TARGET", "LINK_CMD_SET_DURATION",
        "LINK_CMD_SET_MATERIAL", "LINK_CMD_SET_LED",
        "LINK_CMD_SET_UNIT", "LINK_CMD_SET_CLOSE",
    ):
        assert command in source, f"missing ESP-link command {command}"
    assert "#define LINK_VERSION        3u" in source
    assert "#define LINK_REQUEST_BYTES  32u" in source
    assert "#define LINK_RESPONSE_BYTES 32u" in source
    assert "void spi_cs_isr(void) __interrupt(2)" in source
    assert "PEDGE = (PEDGE & 0xF3u) | 0x08u;" in source
    assert "while (!SPI_CLOCK)" in source and "while (SPI_CLOCK)" in source
    assert source.count("if (SPI_CS || !--guard) goto frame_abort;") == 2
    assert "frame_abort:" in source
    abort_path = source.split("frame_abort:", 1)[1].split("static uint8_t link_apply_process_image", 1)[0]
    assert "heater_duty = 0u;" in abort_path and "HEATER_N = 1;" in abort_path
    assert "crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x07u)" in source
    assert "link_crc8(link_request, LINK_REQUEST_BYTES - 1u)" in source
    assert "link_response[31] = link_crc8(link_response, LINK_RESPONSE_BYTES - 1u);" in source
    assert "executor_last_sequence = link_request[2];" in source
    assert "executor_last_beep_event" in source and "executor_last_control_event" in source
    assert "executor_link_age_100ms < EXEC_LINK_TIMEOUT_100MS" in source
    assert "if (executor_link_age_100ms >= EXEC_LINK_TIMEOUT_100MS)" in source
    assert "executor_cooldown_seconds = EXEC_COOLDOWN_SECONDS" in source
    assert "raw_temperature_adc" in source and "raw_humidity_adc" in source
    assert "executor_button_counts[4]" in source
    assert "executor_link_age_100ms = 0u;" in source
    assert "do not race the S3" in source, "linked LCD ownership guard missing"
    linked_display_guard = source.split("do not race the S3", 1)[1].split(
        "#else", 1
    )[0]
    assert "executor_link_age_100ms >= EXEC_LINK_TIMEOUT_100MS" in linked_display_guard
    assert "update_stable_display_temperature(measured_c);" in linked_display_guard
    process_image = source.split("static uint8_t link_apply_process_image", 1)[1].split(
        "static void link_prepare_response", 1
    )[0]
    assert process_image.index("if ((output_flags & 0xF8u)") < process_image.index(
        "executor_link_age_100ms = 0u;"
    ), "malformed process images must not renew the heater heartbeat"
    assert source.count("executor_link_age_100ms = 0u;") == 1, (
        "only a validated process image may renew the heater heartbeat"
    )


def main() -> None:
    preserved_tail = PRESERVED_TAIL.read_bytes()
    assert len(preserved_tail) == 64
    results = {profile: verify_common(profile, preserved_tail) for profile in PROFILES}
    verify_tables()
    verify_ui_and_timing_source()
    verify_esp_link_source()

    safe_listing = results["sn8f5703a_safe"]["listing"]
    full_listing = results["sn8f5703a_full"]["listing"]
    executor_listing = results["sn8f5703a_executor"]["listing"]
    assert "clr\t_HEATER_N" not in safe_listing, "safe profile can activate heater"
    assert "mov\t_PECMD,#0x5a" not in safe_listing, "safe profile contains ISP command"
    assert "mov\t_PERAM,#0x60" not in safe_listing, "safe profile contains ISP source setup"
    assert full_listing.count("clr\t_HEATER_N") == 1, "unexpected full heater-on paths"
    assert "mov\t_PERAM,#0x60" in full_listing
    assert "mov\t_PECMD,#0x5a" in full_listing
    assert "mov\tr0,#_isp_page_buffer" in full_listing
    full_map = results["sn8f5703a_full"]["link_map"]
    stack_match = re.search(r"C:\s+([0-9A-Fa-f]+)\s+s_SSEG", full_map)
    assert stack_match, "full profile linker stack boundary missing"
    assert int(stack_match.group(1), 16) <= 0x60, "direct data overlaps ISP buffer at 0x60"
    assert re.search(r"00000060\s+_isp_page_buffer", full_map), "ISP buffer moved from 0x60"
    assert executor_listing.count("clr\t_HEATER_N") == 1, "executor needs exactly one gated heater-on path"
    assert "mov\t_PECMD,#0x5a" not in executor_listing, "executor must not write SN8 flash"
    executor_manifest = results["sn8f5703a_executor"]["manifest"]
    assert executor_manifest["heater_output_enabled"] is True
    assert executor_manifest["flash_write_enabled"] is False
    assert executor_manifest["esp_executor_mode"] is True
    for profile in PROFILES:
        listing = results[profile]["listing"]
        assert "_timer2_isr:" in listing
        assert "mov\t_TH2,#0xff" in listing
        assert "mov\t_TL2,#0xc0" in listing
        assert "cpl\t_BUZZER" in listing
        assert "cjne\tr7,#0x04" in listing

    summary = {
        profile: {
            "sha256": results[profile]["manifest"]["sha256"],
            "heater_output_enabled": results[profile]["manifest"]["heater_output_enabled"],
            "flash_write_enabled": results[profile]["manifest"]["flash_write_enabled"],
        }
        for profile in PROFILES
    }
    print(json.dumps(summary, indent=2))
    print("Verification passed: stock tail, startup order, tables, stack, standalone UART, SPI-v3 executor CRC/heartbeat/fail-safe, safe heater exclusion, and full-profile gates.")


if __name__ == "__main__":
    main()
