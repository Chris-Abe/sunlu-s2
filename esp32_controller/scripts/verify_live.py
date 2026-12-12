#!/usr/bin/env python3
"""Live acceptance test for the local S3/SN8 controller."""

from __future__ import annotations

import argparse
import json
import math
import os
import re
import socket
import time
import urllib.parse
import urllib.request


class Device:
    def __init__(self, host: str):
        self.host = host
        self.token = ""

    def request(self, path: str, *, method: str = "GET", fields: dict | None = None,
                timeout: float = 5.0):
        data = urllib.parse.urlencode(fields).encode() if fields is not None else None
        headers = {}
        if data is not None:
            if os.environ.get("SUNLU_COMMAND_KEY"):
                headers["X-Dryer-Key"] = os.environ["SUNLU_COMMAND_KEY"]
            headers["Content-Type"] = "application/x-www-form-urlencoded"
        request = urllib.request.Request(f"http://{self.host}{path}", data=data,
                                         headers=headers, method=method)
        with urllib.request.urlopen(request, timeout=timeout) as response:
            body = response.read()
            if "application/json" in response.headers.get("Content-Type", ""):
                return json.loads(body)
            return body.decode(errors="replace")

    def command(self, action: str, **fields):
        return self.request("/api/command", method="POST",
                            fields={"action": action, **fields})


def wait_online(device: Device, timeout: float = 40.0) -> dict:
    deadline = time.monotonic() + timeout
    last_error: Exception | None = None
    while time.monotonic() < deadline:
        try:
            status = device.request("/api/status", timeout=3)
            if status.get("online"):
                return status
        except Exception as error:  # device is expected to reboot during OTA
            last_error = error
        time.sleep(1)
    raise RuntimeError(f"device/SN8 link did not become ready: {last_error}")


def read_sse(host: str, token: str) -> dict:
    with socket.create_connection((host, 81), timeout=5) as connection:
        request = (
            f"GET /events?token={urllib.parse.quote(token)} HTTP/1.1\r\n"
            f"Host: {host}:81\r\nAccept: text/event-stream\r\nConnection: close\r\n\r\n"
        )
        connection.sendall(request.encode())
        connection.settimeout(5)
        received = b""
        deadline = time.monotonic() + 7
        while time.monotonic() < deadline:
            received += connection.recv(4096)
            if b"\r\n\r\n" in received:
                body = received.split(b"\r\n\r\n", 1)[1]
                if re.search(rb"(?:^|\n)data: \{.*\}\r?\n", body):
                    break
        header, body = received.split(b"\r\n\r\n", 1)
        assert b"200 OK" in header and b"text/event-stream" in header
        match = re.search(rb"(?:^|\n)data: (\{.*\})\r?\n", body)
        assert match, "SSE connection did not yield a JSON event"
        return json.loads(match.group(1))


def verify_session_metrics(metrics: dict) -> None:
    assert metrics["source"] in {"empty", "legacy", "recorded"}
    for key in ("peak_c", "overshoot_c", "time_to_target_s", "settling_s",
                "mean_holding_duty_pct", "holding_s", "start_rh", "end_rh",
                "start_ah_g_m3", "end_ah_g_m3", "ah_change_g_m3",
                "final_moisture_trend_g_m3_h"):
        value = metrics[key]
        assert value is None or (type(value) in (int, float) and math.isfinite(value)), key
    if metrics["source"] != "recorded":
        assert metrics["peak_c"] is None
    if metrics["source"] != "recorded" or metrics["target_changed"] or not metrics["normal_drying"]:
        assert all(metrics[key] is None for key in (
            "overshoot_c", "time_to_target_s", "settling_s", "mean_holding_duty_pct",
            "final_moisture_trend_g_m3_h"))
    if metrics["mean_holding_duty_pct"] is not None:
        assert 0 <= metrics["mean_holding_duty_pct"] <= 100 and metrics["holding_s"] > 0


def smoke(device: Device) -> tuple[dict, dict]:
    page = device.request("/")
    assert "Drying graph" in page and "Safety events" in page and "new EventSource" in page
    assert "Reverse orbit" in page and "Heat-up progress" in page and "Alternating halves" in page
    config = device.request("/api/config")
    device.token = config["api_token"]
    assert re.fullmatch(r"[0-9a-f]{32}", device.token)
    assert len(config["profiles"]) == 8
    assert all(0 <= profile["led_mode"] <= 9 for profile in config["profiles"])
    assert 1 <= len(config["custom_led"]["frames"]) <= 12
    assert all(0 <= frame <= 0xFFFF for frame in config["custom_led"]["frames"])
    assert 50 <= config["custom_led"]["frame_duration_ms"] <= 2000
    status = wait_online(device)
    assert 0 < status["raw_temperature_adc"] < 4096
    assert 0 < status["raw_humidity_adc"] < 4096
    assert 0 <= status["humidity_rh"] <= 99
    assert status["sn8_link_age_ms"] < 1500
    assert status["sn8_uptime_s"] >= 0 and status["esp_uptime_s"] >= 0
    assert isinstance(status["wifi_rssi"], int) and status["reset_reason"]
    assert status["safety"]["state"] in {"ok", "warning"}
    assert isinstance(status["safety"]["active"], list)
    safety = device.request("/api/safety/events")
    assert isinstance(safety["active"], list) and isinstance(safety["events"], list)
    assert safety["sequence"] == status["safety"]["sequence"]
    discovery = device.request("/api/mqtt/discovery")
    assert len(discovery["cmps"]) == 21
    assert "safety_warning" in discovery["cmps"]
    assert "safety_last_event" in discovery["cmps"]
    assert "last_completion" in discovery["cmps"]
    assert "drying_complete" in discovery["cmps"]
    history = device.request("/api/history")
    assert isinstance(history["samples"], list) and isinstance(history["sessions"], list)
    assert "Session insights" in page
    verify_session_metrics(status["metrics"])
    verify_session_metrics(history["metrics"])
    for summary in history["sessions"]:
        verify_session_metrics(summary["metrics"])
    saved = next((item for item in history["sessions"]
                  if item.get("has_samples") and item.get("id", 0) > 0), None)
    if saved:
        stored = device.request(f"/api/history/session?id={saved['id']}")
        assert stored["id"] == saved["id"] and stored["samples"]
        assert stored["metrics"] == saved["metrics"]
        assert all(len(sample) == 11 for sample in stored["samples"])
        csv = device.request(f"/api/history/csv?id={saved['id']}")
        assert csv.startswith("elapsed_s,temperature_c,humidity_rh,")
    event = read_sse(device.host, device.token)
    assert event["status"]["online"]
    return config, status


def exercise(device: Device, config: dict, status: dict) -> None:
    profile = config["profiles"][config["active_profile"]]
    device.command("profile", value=profile["index"])
    device.command("save_profile", index=profile["index"], name=profile["name"],
                   target=profile["target_c"], duration=profile["duration_h"],
                   led=profile["led_mode"])
    device.command("program", target=status["target_c"], duration=status["duration_h"],
                   led=profile["led_mode"])

    scheduled = device.command("schedule", value=int(time.time()) + 3600)
    assert scheduled["mode"] == "delayed" and scheduled["schedule_epoch"] > 0
    cancelled = device.command("cancel_schedule")
    assert cancelled["mode"] == "standby" and cancelled["schedule_epoch"] == 0

    device.command("keep_dry", enabled=int(config["keep_dry_enabled"]),
                   rh=config["keep_dry_rh"], temp=config["keep_dry_temp_c"])
    device.command("pid", kp=status["pid"]["kp"], ki=status["pid"]["ki"],
                   kd=status["pid"]["kd"])

    before_sessions = len(device.request("/api/history")["sessions"])
    running = device.command("start")
    assert running["mode"] == "drying"
    time.sleep(1.5)
    running = device.request("/api/status")
    assert running["mode"] == "drying" and running["fan"]
    assert device.request("/api/history")["samples"], "live session did not record a sample"
    stopped = device.command("stop")
    assert stopped["mode"] == "standby" and stopped["heater_duty"] == 0
    after_sessions = len(device.request("/api/history")["sessions"])
    assert after_sessions >= min(12, before_sessions + 1)

    tune_target = min(65, max(40, int(status["target_c"])))
    tuning = device.command("autotune", value=tune_target)
    assert tuning["mode"] == "autotune" and tuning["autotune"]["active"]
    aborted = device.command("abort_autotune")
    assert aborted["mode"] == "standby" and not aborted["autotune"]["active"]


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="sunlu-s2-s3.local")
    parser.add_argument("--exercise", action="store_true",
                        help="exercise commands; requires the heater supply to be physically absent")
    args = parser.parse_args()
    device = Device(args.host)
    config, status = smoke(device)
    if args.exercise:
        exercise(device, config, status)
    print(json.dumps({
        "result": "PASS",
        "device": args.host,
        "sn8_online": True,
        "temperature_c": status["temperature_c"],
        "humidity_rh": status["humidity_rh"],
        "raw_temperature_adc": status["raw_temperature_adc"],
        "raw_humidity_adc": status["raw_humidity_adc"],
        "exercise": args.exercise,
    }, indent=2))


if __name__ == "__main__":
    main()
