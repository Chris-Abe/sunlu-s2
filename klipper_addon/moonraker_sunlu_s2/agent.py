from __future__ import annotations

import argparse
import asyncio
import configparser
import json
import logging
import os
import re
import signal
import time
import urllib.error
import urllib.parse
import urllib.request
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Awaitable, Callable

from . import __version__


LOG = logging.getLogger("moonraker_sunlu_s2")
FRAME_SEPARATOR = b"\x03"
AGENT_NAME = "sunlu_s2"
AGENT_URL = "https://www.reddit.com/r/3Dprinting/comments/1w4cbro/"


class DryerError(RuntimeError):
    def __init__(self, message: str, status: int = 502) -> None:
        super().__init__(message)
        self.status = status


class ValidationError(ValueError):
    pass


@dataclass(frozen=True)
class Settings:
    dryer_url: str
    moonraker_socket: str
    request_timeout: float = 5.0
    poll_interval: float = 1.0
    config_refresh_interval: float = 30.0
    log_level: str = "INFO"
    command_key: str = field(default="", repr=False)

    @classmethod
    def load(cls, path: str) -> "Settings":
        parser = configparser.ConfigParser()
        if not parser.read(path):
            raise FileNotFoundError(f"Configuration file not found: {path}")
        dryer_url = parser.get("dryer", "url").strip().rstrip("/")
        moonraker_socket = os.path.expanduser(parser.get("moonraker", "socket"))
        if not dryer_url.startswith(("http://", "https://")):
            raise ValueError("dryer.url must start with http:// or https://")
        return cls(
            dryer_url=dryer_url,
            command_key=parser.get("dryer", "command_key", fallback="").strip(),
            moonraker_socket=moonraker_socket,
            request_timeout=parser.getfloat("dryer", "request_timeout", fallback=5.0),
            poll_interval=parser.getfloat("dryer", "poll_interval", fallback=1.0),
            config_refresh_interval=parser.getfloat(
                "dryer", "config_refresh_interval", fallback=30.0
            ),
            log_level=parser.get("agent", "log_level", fallback="INFO").upper(),
        )


class DryerClient:
    def __init__(self, settings: Settings) -> None:
        self.settings = settings

    def _request_sync(
        self, path: str, form: dict[str, Any] | None = None
    ) -> dict[str, Any]:
        url = f"{self.settings.dryer_url}{path}"
        data = None
        headers = {"Accept": "application/json"}
        if form is not None:
            if self.settings.command_key:
                headers["X-Dryer-Key"] = self.settings.command_key
            data = urllib.parse.urlencode(form).encode("utf-8")
            headers["Content-Type"] = "application/x-www-form-urlencoded"
        request = urllib.request.Request(url, data=data, headers=headers)
        try:
            with urllib.request.urlopen(
                request, timeout=self.settings.request_timeout
            ) as response:
                payload = response.read().decode("utf-8")
        except urllib.error.HTTPError as exc:
            body = exc.read().decode("utf-8", "replace")
            try:
                detail = json.loads(body).get("error", body)
            except json.JSONDecodeError:
                detail = body
            raise DryerError(f"Dryer rejected request: {detail}", exc.code) from exc
        except (urllib.error.URLError, TimeoutError, OSError) as exc:
            raise DryerError(f"Dryer is unavailable: {exc}", 503) from exc
        try:
            result = json.loads(payload)
        except json.JSONDecodeError as exc:
            raise DryerError("Dryer returned invalid JSON") from exc
        if not isinstance(result, dict):
            raise DryerError("Dryer returned an unexpected response")
        return result

    async def get(self, path: str) -> dict[str, Any]:
        return await asyncio.to_thread(self._request_sync, path)

    async def command(self, action: str, **params: Any) -> dict[str, Any]:
        form = {"action": action}
        form.update(params)
        return await asyncio.to_thread(self._request_sync, "/api/command", form)


def bounded_int(value: Any, name: str, low: int, high: int) -> int:
    try:
        number = int(value)
    except (TypeError, ValueError) as exc:
        raise ValidationError(f"{name} must be an integer") from exc
    if number < low or number > high:
        raise ValidationError(f"{name} must be between {low} and {high}")
    return number


def bounded_float(value: Any, name: str, low: float, high: float) -> float:
    try:
        number = float(value)
    except (TypeError, ValueError) as exc:
        raise ValidationError(f"{name} must be a number") from exc
    if number < low or number > high:
        raise ValidationError(f"{name} must be between {low:g} and {high:g}")
    return number


def boolean_int(value: Any, name: str) -> int:
    if isinstance(value, str):
        normalized = value.strip().lower()
        if normalized in {"1", "true", "yes", "on", "enabled"}:
            return 1
        if normalized in {"0", "false", "no", "off", "disabled"}:
            return 0
    if value in (0, 1, False, True):
        return int(bool(value))
    raise ValidationError(f"{name} must be true/false or 1/0")


def led_mode(value: Any) -> int:
    if isinstance(value, str):
        modes = {
            "off": 0,
            "default": 1,
            "bounce": 1,
            "run": 2,
            "orbit": 2,
            "reverse-orbit": 3,
            "reverse": 3,
            "comet": 4,
            "heat-up-progress": 5,
            "heat-progress": 5,
            "heat": 5,
            "time-remaining": 6,
            "time": 6,
            "alternating-halves": 7,
            "halves": 7,
            "solid": 8,
            "custom": 9,
            "custom-animation": 9,
        }
        normalized = value.strip().lower().replace("_", "-").replace(" ", "-")
        if normalized in modes:
            return modes[normalized]
    return bounded_int(value, "LED", 0, 9)


def cooldown_mode(value: Any) -> int:
    if isinstance(value, str):
        modes = {"time": 0, "timer": 0, "temperature": 1, "temp": 1}
        normalized = value.strip().lower()
        if normalized in modes:
            return modes[normalized]
    return bounded_int(value, "MODE", 0, 1)


class SunluAgent:
    MACRO_METHODS = (
        "sunlu_s2_status",
        "sunlu_s2_events",
        "sunlu_s2_config",
        "sunlu_s2_start",
        "sunlu_s2_stop",
        "sunlu_s2_select_profile",
        "sunlu_s2_set_program",
        "sunlu_s2_save_profile",
        "sunlu_s2_schedule",
        "sunlu_s2_cancel_schedule",
        "sunlu_s2_set_keep_dry",
        "sunlu_s2_set_smart_dry",
        "sunlu_s2_set_fan_cooldown",
        "sunlu_s2_set_pid",
        "sunlu_s2_set_calibration",
        "sunlu_s2_preview_led",
        "sunlu_s2_autotune_start",
        "sunlu_s2_autotune_abort",
        "sunlu_s2_autotune_accept",
        "sunlu_s2_autotune_reject",
        "sunlu_s2_clear_fault",
    )

    def __init__(self, settings: Settings) -> None:
        self.settings = settings
        self.dryer = DryerClient(settings)
        self.reader: asyncio.StreamReader | None = None
        self.writer: asyncio.StreamWriter | None = None
        self.reader_task: asyncio.Task[None] | None = None
        self.pending: dict[int, asyncio.Future[Any]] = {}
        self.request_id = 0
        self.write_lock = asyncio.Lock()
        self.stop_event = asyncio.Event()
        self.status: dict[str, Any] | None = None
        self.config: dict[str, Any] | None = None
        self.last_config_fetch = 0.0
        self.last_event_payload = ""
        self.last_event_sent = 0.0
        self.dryer_reachable = False
        self.last_completion_sequence: int | None = None
        self.last_safety_sequence: int | None = None

    async def run(self) -> None:
        poll_task = asyncio.create_task(self._poll_dryer(), name="dryer-poll")
        moonraker_task = asyncio.create_task(
            self._moonraker_reconnect_loop(), name="moonraker"
        )
        await self.stop_event.wait()
        for task in (poll_task, moonraker_task):
            task.cancel()
        await asyncio.gather(poll_task, moonraker_task, return_exceptions=True)
        await self._disconnect()

    def stop(self) -> None:
        self.stop_event.set()

    async def _moonraker_reconnect_loop(self) -> None:
        delay = 1.0
        while not self.stop_event.is_set():
            try:
                await self._moonraker_session()
                delay = 1.0
            except asyncio.CancelledError:
                raise
            except Exception as exc:
                LOG.warning("Moonraker connection lost: %s", exc)
            await self._disconnect()
            try:
                await asyncio.wait_for(self.stop_event.wait(), timeout=delay)
            except asyncio.TimeoutError:
                pass
            delay = min(delay * 2, 15.0)

    async def _moonraker_session(self) -> None:
        self.reader, self.writer = await asyncio.open_unix_connection(
            self.settings.moonraker_socket
        )
        self.reader_task = asyncio.create_task(self._read_frames(), name="moonraker-read")
        await self.call_moonraker(
            "server.connection.identify",
            {
                "client_name": AGENT_NAME,
                "version": __version__,
                "type": "agent",
                "url": AGENT_URL,
            },
        )
        for method in self.MACRO_METHODS:
            await self.call_moonraker(
                "connection.register_remote_method", {"method_name": method}
            )
        LOG.info("Connected to Moonraker and registered %d methods", len(self.MACRO_METHODS))
        await self._send_state_event(force=True)
        await self.reader_task

    async def _disconnect(self) -> None:
        task, self.reader_task = self.reader_task, None
        if task is not None and task is not asyncio.current_task() and not task.done():
            task.cancel()
            await asyncio.gather(task, return_exceptions=True)
        writer, self.writer = self.writer, None
        self.reader = None
        if writer is not None:
            writer.close()
            try:
                await writer.wait_closed()
            except OSError:
                pass
        for future in self.pending.values():
            if not future.done():
                future.set_exception(ConnectionError("Moonraker disconnected"))
        self.pending.clear()

    async def _read_frames(self) -> None:
        assert self.reader is not None
        while True:
            raw = await self.reader.readuntil(FRAME_SEPARATOR)
            payload = raw[:-1]
            if not payload:
                continue
            try:
                message = json.loads(payload)
            except json.JSONDecodeError:
                LOG.warning("Ignoring malformed JSON from Moonraker")
                continue
            await self._handle_moonraker_message(message)

    async def _handle_moonraker_message(self, message: dict[str, Any]) -> None:
        if "method" in message:
            method = message.get("method")
            if isinstance(method, str) and method.startswith("sunlu_s2"):
                asyncio.create_task(self._dispatch_request(message))
            else:
                LOG.debug("Ignoring Moonraker notification %s", method)
            return
        request_id = message.get("id")
        future = self.pending.pop(request_id, None)
        if future is None:
            return
        if "error" in message:
            error = message["error"]
            future.set_exception(RuntimeError(error.get("message", str(error))))
        else:
            future.set_result(message.get("result"))

    async def _dispatch_request(self, request: dict[str, Any]) -> None:
        method = str(request.get("method", ""))
        params = request.get("params") or {}
        request_id = request.get("id")
        try:
            if not isinstance(params, dict):
                raise ValidationError("parameters must be an object")
            result = await self.dispatch(method, params)
            if request_id is not None:
                await self._send_json(
                    {"jsonrpc": "2.0", "result": result, "id": request_id}
                )
            else:
                await self._respond_to_gcode(self._success_message(method, result), False)
        except Exception as exc:
            LOG.warning("%s failed: %s", method, exc)
            if request_id is not None:
                status = exc.status if isinstance(exc, DryerError) else 400
                try:
                    await self._send_json(
                        {
                            "jsonrpc": "2.0",
                            "error": {"code": status, "message": str(exc)},
                            "id": request_id,
                        }
                    )
                except (ConnectionError, OSError):
                    pass
            else:
                await self._respond_to_gcode(f"SUNLU S2: {exc}", True)

    async def call_moonraker(self, method: str, params: dict[str, Any]) -> Any:
        if self.writer is None:
            raise ConnectionError("Moonraker is not connected")
        self.request_id += 1
        request_id = self.request_id
        future = asyncio.get_running_loop().create_future()
        self.pending[request_id] = future
        await self._send_json(
            {
                "jsonrpc": "2.0",
                "method": method,
                "params": params,
                "id": request_id,
            }
        )
        try:
            return await asyncio.wait_for(future, timeout=10.0)
        finally:
            self.pending.pop(request_id, None)

    async def _send_json(self, message: dict[str, Any]) -> None:
        writer = self.writer
        if writer is None:
            raise ConnectionError("Moonraker is not connected")
        data = json.dumps(message, separators=(",", ":")).encode() + FRAME_SEPARATOR
        async with self.write_lock:
            writer.write(data)
            await writer.drain()

    async def _respond_to_gcode(self, message: str, error: bool) -> None:
        if self.writer is None:
            return
        safe = message.replace("\\", "\\\\").replace('"', "'").replace("\n", " ")
        if error:
            safe = f"ERROR - {safe}"
        try:
            await self.call_moonraker(
                "printer.gcode.script",
                {"script": f'_SUNLU_RESPONSE MSG="{safe[:300]}"'},
            )
        except Exception as exc:
            LOG.debug("Could not write response to G-code console: %s", exc)

    async def _poll_dryer(self) -> None:
        while not self.stop_event.is_set():
            try:
                status = await self.dryer.get("/api/status")
                became_reachable = not self.dryer_reachable
                self.dryer_reachable = True
                self.status = status
                await self._process_transition_hooks(status)
                now = time.monotonic()
                if self.config is None or now - self.last_config_fetch >= self.settings.config_refresh_interval:
                    self.config = await self.dryer.get("/api/config")
                    self.config.pop("api_token", None)
                    self.last_config_fetch = now
                await self._send_state_event(force=became_reachable)
            except asyncio.CancelledError:
                raise
            except Exception as exc:
                if self.dryer_reachable:
                    LOG.warning("Dryer connection lost: %s", exc)
                    self.dryer_reachable = False
                    await self._send_state_event(force=True, error=str(exc))
            try:
                await asyncio.wait_for(
                    self.stop_event.wait(), timeout=self.settings.poll_interval
                )
            except asyncio.TimeoutError:
                pass

    @staticmethod
    def _hook_token(value: Any, fallback: str = "unknown") -> str:
        token = re.sub(r"[^A-Za-z0-9_.-]+", "_", str(value or fallback)).strip("_")
        return (token or fallback)[:48]

    @staticmethod
    def _hook_number(value: Any) -> float:
        try:
            return float(value)
        except (TypeError, ValueError):
            return 0.0

    async def _run_transition_hook(self, script: str) -> None:
        if self.writer is None:
            return
        try:
            await self.call_moonraker("printer.gcode.script", {"script": script})
        except Exception as exc:
            LOG.warning("Dryer hook failed: %s", exc)

    async def _process_transition_hooks(self, status: dict[str, Any]) -> None:
        completion = status.get("completion") or {}
        completion_sequence = int(completion.get("sequence") or 0)
        previous_completion = self.last_completion_sequence
        self.last_completion_sequence = completion_sequence
        if previous_completion is not None and completion_sequence > previous_completion:
            reason = self._hook_token(completion.get("reason"), "unknown")
            if reason != "none":
                await self._run_transition_hook(
                    "_SUNLU_DRYER_COMPLETE_HOOK "
                    f"REASON={reason} "
                    f"PROFILE={self._hook_token(status.get('active_profile'), '0')} "
                    f"TEMPERATURE={self._hook_number(status.get('temperature_c')):.1f} "
                    f"TARGET={self._hook_number(status.get('target_c')):.1f}"
                )

        safety = status.get("safety") or {}
        safety_sequence = int(safety.get("sequence") or 0)
        previous_safety = self.last_safety_sequence
        self.last_safety_sequence = safety_sequence
        if previous_safety is not None and safety_sequence > previous_safety:
            warning = self._hook_token(safety.get("last_event"), "unknown")
            if warning != "none":
                await self._run_transition_hook(
                    "_SUNLU_DRYER_FAULT_HOOK "
                    f"WARNING={warning} "
                    f"TEMPERATURE={self._hook_number(status.get('temperature_c')):.1f} "
                    f"TARGET={self._hook_number(status.get('target_c')):.1f} "
                    f"SN8_FAULT={int(status.get('sn8_fault') or 0)}"
                )

    async def _send_state_event(
        self, force: bool = False, error: str | None = None
    ) -> None:
        event = {
            "reachable": self.dryer_reachable,
            "status": self.status if self.dryer_reachable else None,
            "error": error,
            "updated_epoch": int(time.time()),
        }
        fingerprint = json.dumps(
            {"reachable": event["reachable"], "status": event["status"], "error": error},
            sort_keys=True,
            separators=(",", ":"),
        )
        now = time.monotonic()
        if not force and fingerprint == self.last_event_payload and now - self.last_event_sent < 15:
            return
        self.last_event_payload = fingerprint
        self.last_event_sent = now
        if self.writer is None:
            return
        try:
            await self.call_moonraker(
                "connection.send_event", {"event": "status", "data": event}
            )
        except Exception as exc:
            LOG.debug("Could not publish status event: %s", exc)

    async def _fresh_config(self) -> dict[str, Any]:
        config = await self.dryer.get("/api/config")
        config.pop("api_token", None)
        self.config = config
        self.last_config_fetch = time.monotonic()
        return config

    async def _fresh_status(self) -> dict[str, Any]:
        self.status = await self.dryer.get("/api/status")
        self.dryer_reachable = True
        await self._send_state_event(force=True)
        return self.status

    async def _profile_index(self, value: Any) -> int:
        if isinstance(value, (int, float)) or str(value).strip().isdigit():
            return bounded_int(value, "PROFILE", 0, 7)
        config = await self._fresh_config()
        requested = str(value).strip().casefold()
        matches = [
            int(profile["index"])
            for profile in config.get("profiles", [])
            if str(profile.get("name", "")).casefold() == requested
        ]
        if len(matches) != 1:
            raise ValidationError(f"unknown profile: {value}")
        return matches[0]

    async def _run_command(self, action: str, **params: Any) -> dict[str, Any]:
        result = await self.dryer.command(action, **params)
        self.status = result
        self.dryer_reachable = True
        if action in {
            "profile", "program", "save_profile", "profile_behavior", "smart_dry", "keep_dry", "fan_cooldown", "pid", "calibration"
        }:
            await self._fresh_config()
        await self._send_state_event(force=True)
        return result

    async def dispatch(self, method: str, params: dict[str, Any]) -> Any:
        aliases = {
            "sunlu_s2.status": "sunlu_s2_status",
            "sunlu_s2.events": "sunlu_s2_events",
            "sunlu_s2.config": "sunlu_s2_config",
            "sunlu_s2.history": "sunlu_s2_history",
            "sunlu_s2.start": "sunlu_s2_start",
            "sunlu_s2.stop": "sunlu_s2_stop",
            "sunlu_s2.select_profile": "sunlu_s2_select_profile",
            "sunlu_s2.set_program": "sunlu_s2_set_program",
            "sunlu_s2.save_profile": "sunlu_s2_save_profile",
            "sunlu_s2.schedule": "sunlu_s2_schedule",
            "sunlu_s2.cancel_schedule": "sunlu_s2_cancel_schedule",
            "sunlu_s2.set_keep_dry": "sunlu_s2_set_keep_dry",
            "sunlu_s2.set_smart_dry": "sunlu_s2_set_smart_dry",
            "sunlu_s2.set_fan_cooldown": "sunlu_s2_set_fan_cooldown",
            "sunlu_s2.set_pid": "sunlu_s2_set_pid",
            "sunlu_s2.set_calibration": "sunlu_s2_set_calibration",
            "sunlu_s2.preview_led": "sunlu_s2_preview_led",
            "sunlu_s2.autotune_start": "sunlu_s2_autotune_start",
            "sunlu_s2.autotune_abort": "sunlu_s2_autotune_abort",
            "sunlu_s2.autotune_accept": "sunlu_s2_autotune_accept",
            "sunlu_s2.autotune_reject": "sunlu_s2_autotune_reject",
            "sunlu_s2.clear_fault": "sunlu_s2_clear_fault",
        }
        method = aliases.get(method, method)

        if method == "sunlu_s2_status":
            return await self._fresh_status()
        if method == "sunlu_s2_events":
            return await self.dryer.get("/api/safety/events")
        if method == "sunlu_s2_config":
            return await self._fresh_config()
        if method == "sunlu_s2_history":
            return await self.dryer.get("/api/history")
        if method == "sunlu_s2_start":
            profile = params.get("profile")
            if profile not in (None, ""):
                await self._run_command("profile", value=await self._profile_index(profile))
            return await self._run_command("start")
        if method == "sunlu_s2_stop":
            return await self._run_command("stop")
        if method == "sunlu_s2_select_profile":
            value = params.get("profile", params.get("value"))
            return await self._run_command("profile", value=await self._profile_index(value))
        if method == "sunlu_s2_set_program":
            return await self._run_command(
                "program",
                target=bounded_int(params.get("target"), "TARGET", 35, 70),
                duration=bounded_int(params.get("hours", params.get("duration")), "HOURS", 0, 99),
                led=led_mode(params.get("led", 1)),
            )
        if method == "sunlu_s2_save_profile":
            name = str(params.get("name", "")).strip()
            if not name or len(name.encode("utf-8")) > 15:
                raise ValidationError("NAME must contain 1 to 15 UTF-8 bytes")
            return await self._run_command(
                "save_profile",
                index=bounded_int(params.get("index"), "INDEX", 0, 7),
                name=name,
                target=bounded_int(params.get("target"), "TARGET", 35, 70),
                duration=bounded_int(params.get("hours", params.get("duration")), "HOURS", 0, 99),
                led=led_mode(params.get("led", 1)),
            )
        if method == "sunlu_s2_schedule":
            return await self._run_command(
                "schedule", value=bounded_int(params.get("epoch", params.get("value")), "EPOCH", 1, 2147483647)
            )
        if method == "sunlu_s2_cancel_schedule":
            return await self._run_command("cancel_schedule")
        if method == "sunlu_s2_set_keep_dry":
            return await self._run_command(
                "keep_dry",
                enabled=boolean_int(params.get("enabled"), "ENABLED"),
                rh=bounded_int(params.get("rh"), "RH", 5, 80),
                temp=bounded_int(params.get("temp"), "TEMP", 35, 60),
            )
        if method == "sunlu_s2_set_smart_dry":
            return await self._run_command(
                "smart_dry",
                enabled=boolean_int(params.get("enabled"), "ENABLED"),
                minimum_hours=bounded_int(params.get("minimum_hours"), "MINIMUM_HOURS", 0, 24),
                stable_minutes=bounded_int(params.get("stable_minutes"), "STABLE_MINUTES", 5, 120),
            )
        if method == "sunlu_s2_set_fan_cooldown":
            return await self._run_command(
                "fan_cooldown",
                mode=cooldown_mode(params.get("mode")),
                minutes=bounded_int(params.get("minutes"), "MINUTES", 0, 60),
                temp=bounded_int(params.get("temp"), "TEMP", 25, 60),
                max_minutes=bounded_int(params.get("max_minutes"), "MAX_MINUTES", 1, 60),
            )
        if method == "sunlu_s2_set_pid":
            return await self._run_command(
                "pid",
                kp=bounded_float(params.get("kp"), "KP", 0, 100),
                ki=bounded_float(params.get("ki"), "KI", 0, 5),
                kd=0,
            )
        if method == "sunlu_s2_set_calibration":
            return await self._run_command(
                "calibration",
                temperature=bounded_float(params.get("temperature"), "TEMPERATURE", -5, 5),
                humidity=bounded_float(params.get("humidity"), "HUMIDITY", -20, 20),
            )
        if method == "sunlu_s2_preview_led":
            return await self._run_command("preview_led", value=led_mode(params.get("mode", params.get("value"))))
        if method == "sunlu_s2_autotune_start":
            return await self._run_command(
                "autotune", value=bounded_int(params.get("target", params.get("value")), "TARGET", 40, 65)
            )
        if method == "sunlu_s2_autotune_abort":
            return await self._run_command("abort_autotune")
        if method == "sunlu_s2_autotune_accept":
            return await self._run_command("accept_autotune")
        if method == "sunlu_s2_autotune_reject":
            return await self._run_command("reject_autotune")
        if method == "sunlu_s2_clear_fault":
            return await self._run_command("clear_fault")
        raise ValidationError(f"unknown agent method: {method}")

    def _success_message(self, method: str, result: Any) -> str:
        if method == "sunlu_s2_status" and isinstance(result, dict):
            pid = result.get("pid") or {}
            tune = result.get("autotune") or {}
            safety = result.get("safety") or {}
            completion = result.get("completion") or {}
            schedule = int(result.get("schedule_epoch") or 0)
            return (
                f"SUNLU S2: {result.get('mode', 'unknown')}, "
                f"{result.get('temperature_c', '?')} C / {result.get('target_c', '?')} C, "
                f"RH {result.get('humidity_rh', '?')}%, AH {result.get('absolute_humidity_g_m3', '?')} g/m3, "
                f"dew {result.get('dew_point_c', '?')} C, state {result.get('drying_state', '?')}, "
                f"heater {result.get('heater_duty', '?')}/255, "
                f"program {result.get('duration_h', '?')} h, PI {pid.get('kp', '?')}/{pid.get('ki', '?')}, "
                f"schedule {schedule or 'off'}, LED preview {'on' if result.get('led_preview') else 'off'}, "
                f"autotune {tune.get('phase', 'idle')}, "
                f"safety {safety.get('state', 'unknown')} "
                f"(last {safety.get('last_event', 'none')}), "
                f"completion {completion.get('reason', 'none')}"
            )
        if method == "sunlu_s2_events" and isinstance(result, dict):
            events = result.get("events") or []
            active = result.get("active") or []
            if not events:
                return f"SUNLU S2 safety: {len(active)} active, no warnings recorded"
            latest = events[0]
            return (
                f"SUNLU S2 safety: {len(active)} active, last "
                f"{latest.get('label', latest.get('code', 'unknown'))} at "
                f"{latest.get('temperature_c', '?')} C, heater "
                f"{latest.get('heater_duty', '?')}/255"
            )
        if method == "sunlu_s2_config" and isinstance(result, dict):
            profiles = result.get("profiles") or []
            active = int(result.get("active_profile") or 0)
            profile = next(
                (item for item in profiles if int(item.get("index", -1)) == active),
                {},
            )
            cooldown_mode_name = (
                "temperature" if int(result.get("fan_cooldown_mode") or 0) == 1 else "time"
            )
            return (
                f"SUNLU S2 config: profile {active} {profile.get('name', '?')} "
                f"({profile.get('target_c', '?')} C, {profile.get('duration_h', '?')} h), "
                f"smart-dry {'on' if profile.get('smart_dry_enabled') else 'off'} "
                f"(min {profile.get('smart_dry_minimum_h', '?')} h, "
                f"stable {profile.get('smart_dry_stable_minutes', '?')} min), "
                f"keep-dry {'on' if result.get('keep_dry_enabled') else 'off'} "
                f"at RH {result.get('keep_dry_rh', '?')}% / {result.get('keep_dry_temp_c', '?')} C, "
                f"cooldown {cooldown_mode_name} "
                f"({result.get('fan_cooldown_minutes', '?')} min, "
                f"{result.get('fan_cooldown_temp_c', '?')} C, "
                f"max {result.get('fan_cooldown_max_minutes', '?')} min), "
                f"calibration {result.get('temperature_offset_c', '?')} C / "
                f"{result.get('humidity_offset_rh', '?')}% RH"
            )
        labels = {
            "sunlu_s2_start": "drying started",
            "sunlu_s2_stop": "drying stopped",
            "sunlu_s2_select_profile": "profile selected",
            "sunlu_s2_set_program": "program updated",
            "sunlu_s2_save_profile": "profile saved",
            "sunlu_s2_schedule": "delayed start scheduled",
            "sunlu_s2_cancel_schedule": "delayed start cancelled",
            "sunlu_s2_set_keep_dry": "keep-dry updated",
            "sunlu_s2_set_smart_dry": "smart drying updated",
            "sunlu_s2_set_fan_cooldown": "fan cooldown updated",
            "sunlu_s2_set_pid": "PI settings updated",
            "sunlu_s2_set_calibration": "sensor calibration updated",
            "sunlu_s2_preview_led": "LED preview updated",
            "sunlu_s2_autotune_start": "autotune started",
            "sunlu_s2_autotune_abort": "autotune aborted",
            "sunlu_s2_autotune_accept": "autotune proposal accepted",
            "sunlu_s2_autotune_reject": "autotune proposal rejected",
            "sunlu_s2_clear_fault": "fault clear requested",
        }
        return f"SUNLU S2: {labels.get(method, 'command completed')}"


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Standalone SUNLU S2 Moonraker agent")
    parser.add_argument("--config", required=True, help="Path to agent INI file")
    return parser.parse_args()


async def async_main(config_path: str) -> None:
    settings = Settings.load(config_path)
    logging.basicConfig(
        level=getattr(logging, settings.log_level, logging.INFO),
        format="%(asctime)s %(levelname)s %(name)s: %(message)s",
    )
    agent = SunluAgent(settings)
    loop = asyncio.get_running_loop()
    for sig in (signal.SIGINT, signal.SIGTERM):
        loop.add_signal_handler(sig, agent.stop)
    LOG.info("Starting SUNLU S2 Moonraker agent %s", __version__)
    await agent.run()


def main() -> None:
    args = parse_args()
    asyncio.run(async_main(args.config))


if __name__ == "__main__":
    main()
