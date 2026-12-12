from __future__ import annotations

import asyncio
import json
import tempfile
import unittest
from pathlib import Path
from typing import Any

from moonraker_sunlu_s2.agent import FRAME_SEPARATOR, Settings, SunluAgent, ValidationError, led_mode


STATUS = {
    "online": True,
    "mode": "standby",
    "temperature_c": 28.4,
    "target_c": 65,
    "humidity_rh": 30,
    "absolute_humidity_g_m3": 9.12,
    "dew_point_c": 9.6,
    "drying_state": "idle",
    "heater_duty": 0,
    "safety": {"warning": False, "state": "ok", "active": [], "last_event": "none"},
}
CONFIG = {
    "api_token": "must-not-leak",
    "active_profile": 1,
    "profiles": [
        {"index": 0, "name": "PLA", "target_c": 50, "duration_h": 6, "led_mode": 1},
        {"index": 1, "name": "PETG", "target_c": 65, "duration_h": 9, "led_mode": 2},
    ],
}


class FakeDryer:
    def __init__(self) -> None:
        self.commands: list[tuple[str, dict[str, Any]]] = []

    async def get(self, path: str) -> dict[str, Any]:
        if path == "/api/status":
            return dict(STATUS)
        if path == "/api/config":
            return json.loads(json.dumps(CONFIG))
        if path == "/api/history":
            return {"samples": [[0, 28.4, 30, 0]], "sessions": []}
        if path == "/api/safety/events":
            return {"warning": False, "active": [], "events": [], "sequence": 0}
        raise AssertionError(path)

    async def command(self, action: str, **params: Any) -> dict[str, Any]:
        self.commands.append((action, params))
        result = dict(STATUS)
        if action == "start":
            result["mode"] = "drying"
        return result


def make_agent(socket: str = "/tmp/not-used.sock") -> tuple[SunluAgent, FakeDryer]:
    agent = SunluAgent(
        Settings(
            dryer_url="http://dryer.test",
            moonraker_socket=socket,
            poll_interval=60,
            config_refresh_interval=60,
        )
    )
    dryer = FakeDryer()
    agent.dryer = dryer  # type: ignore[assignment]
    return agent, dryer


class CommandContractTests(unittest.IsolatedAsyncioTestCase):
    async def test_transition_hooks_skip_baseline_and_emit_new_sequences_once(self) -> None:
        agent, _ = make_agent()
        calls: list[tuple[str, dict[str, Any]]] = []

        async def record(method: str, params: dict[str, Any]) -> str:
            calls.append((method, params))
            return "ok"

        agent.writer = object()  # type: ignore[assignment]
        agent.call_moonraker = record  # type: ignore[method-assign]
        baseline = dict(STATUS)
        baseline.update({
            "active_profile": 1,
            "sn8_fault": 0,
            "completion": {"sequence": 4, "reason": "timer"},
            "safety": {"sequence": 7, "last_event": "sn8_fault"},
        })
        await agent._process_transition_hooks(baseline)
        self.assertEqual(calls, [])

        completed = json.loads(json.dumps(baseline))
        completed["completion"] = {"sequence": 5, "reason": "moisture_stable"}
        await agent._process_transition_hooks(completed)
        await agent._process_transition_hooks(completed)
        self.assertEqual(len(calls), 1)
        self.assertIn("_SUNLU_DRYER_COMPLETE_HOOK", calls[0][1]["script"])
        self.assertIn("REASON=moisture_stable", calls[0][1]["script"])

        faulted = json.loads(json.dumps(completed))
        faulted["sn8_fault"] = 3
        faulted["safety"] = {"sequence": 8, "last_event": "sn8_link_lost"}
        await agent._process_transition_hooks(faulted)
        self.assertEqual(len(calls), 2)
        self.assertIn("_SUNLU_DRYER_FAULT_HOOK", calls[1][1]["script"])
        self.assertIn("WARNING=sn8_link_lost", calls[1][1]["script"])

    def test_hook_file_is_disabled_and_user_owned_by_default(self) -> None:
        hooks = (Path(__file__).parents[1] / "config" / "sunlu_s2_hooks.cfg").read_text()
        installer = (Path(__file__).parents[1] / "install.sh").read_text()
        self.assertIn("variable_completion_enabled: 0", hooks)
        self.assertIn("variable_fault_enabled: 0", hooks)
        self.assertIn("DRYER_HOOKS", hooks)
        self.assertIn('if [[ ! -e "$HOOK_CONFIG" ]]', installer)

    async def test_console_response_uses_built_in_macro_helper(self) -> None:
        agent, _ = make_agent()
        calls: list[tuple[str, dict[str, Any]]] = []

        async def record(method: str, params: dict[str, Any]) -> str:
            calls.append((method, params))
            return "ok"

        agent.writer = object()  # type: ignore[assignment]
        agent.call_moonraker = record  # type: ignore[method-assign]
        await agent._respond_to_gcode("SUNLU S2: standby", False)
        self.assertEqual(calls[0][0], "printer.gcode.script")
        self.assertIn("_SUNLU_RESPONSE", calls[0][1]["script"])
        self.assertNotIn("RESPOND TYPE=", calls[0][1]["script"])

    async def test_complete_control_contract(self) -> None:
        agent, dryer = make_agent()
        calls = [
            ("sunlu_s2.start", {"profile": "PETG"}),
            ("sunlu_s2.stop", {}),
            ("sunlu_s2.select_profile", {"profile": "PLA"}),
            ("sunlu_s2.set_program", {"target": 60, "hours": 8, "led": "run"}),
            (
                "sunlu_s2.save_profile",
                {"index": 6, "name": "Nylon", "target": 65, "hours": 10, "led": "default"},
            ),
            ("sunlu_s2.schedule", {"epoch": 1788400000}),
            ("sunlu_s2.cancel_schedule", {}),
            ("sunlu_s2.set_keep_dry", {"enabled": True, "rh": 25, "temp": 45}),
            ("sunlu_s2.set_smart_dry", {"enabled": True, "minimum_hours": 2, "stable_minutes": 20}),
            (
                "sunlu_s2.set_fan_cooldown",
                {"mode": "temp", "minutes": 0, "temp": 45, "max_minutes": 15},
            ),
            ("sunlu_s2.set_pid", {"kp": 18.226, "ki": 0.0563}),
            ("sunlu_s2.set_calibration", {"temperature": 0.4, "humidity": -2.0}),
            ("sunlu_s2.preview_led", {"mode": "reverse-orbit"}),
            ("sunlu_s2.autotune_start", {"target": 65}),
            ("sunlu_s2.autotune_abort", {}),
            ("sunlu_s2.autotune_accept", {}),
            ("sunlu_s2.autotune_reject", {}),
            ("sunlu_s2.clear_fault", {}),
        ]
        for method, params in calls:
            await agent.dispatch(method, params)

        actions = [action for action, _ in dryer.commands]
        self.assertEqual(actions[:2], ["profile", "start"])
        self.assertEqual(actions[2:], [
            "stop", "profile", "program", "save_profile", "schedule",
            "cancel_schedule", "keep_dry", "smart_dry", "fan_cooldown", "pid", "calibration",
            "preview_led", "autotune", "abort_autotune", "accept_autotune",
            "reject_autotune", "clear_fault",
        ])
        pid = next(params for action, params in dryer.commands if action == "pid")
        self.assertEqual(pid["kd"], 0)
        preview = next(params for action, params in dryer.commands if action == "preview_led")
        self.assertEqual(preview["value"], 3)

    async def test_queries_strip_sse_token(self) -> None:
        agent, _ = make_agent()
        config = await agent.dispatch("sunlu_s2.config", {})
        self.assertNotIn("api_token", config)
        self.assertIn("samples", await agent.dispatch("sunlu_s2.history", {}))
        self.assertIn("events", await agent.dispatch("sunlu_s2.events", {}))

    async def test_macro_query_messages_include_relevant_settings(self) -> None:
        agent, _ = make_agent()
        status = dict(STATUS)
        status.update({
            "duration_h": 9,
            "schedule_epoch": 0,
            "led_preview": False,
            "pid": {"kp": 18.226, "ki": 0.0563},
            "autotune": {"phase": "idle"},
        })
        status_message = agent._success_message("sunlu_s2_status", status)
        self.assertIn("PI 18.226/0.0563", status_message)
        self.assertIn("schedule off", status_message)
        self.assertIn("safety ok", status_message)

        events_message = agent._success_message(
            "sunlu_s2_events",
            {"active": [], "events": [{"label": "SN8 safety fault", "temperature_c": 65.2, "heater_duty": 0}]},
        )
        self.assertIn("SN8 safety fault", events_message)

        config = dict(CONFIG)
        config.update({
            "keep_dry_enabled": False,
            "keep_dry_rh": 25,
            "keep_dry_temp_c": 45,
            "fan_cooldown_mode": 1,
            "fan_cooldown_minutes": 0,
            "fan_cooldown_temp_c": 45,
            "fan_cooldown_max_minutes": 15,
        })
        config["profiles"] = [dict(profile, smart_dry_enabled=False,
                                   smart_dry_minimum_h=2,
                                   smart_dry_stable_minutes=20)
                              for profile in config["profiles"]]
        config_message = agent._success_message("sunlu_s2_config", config)
        self.assertIn("profile 1 PETG", config_message)
        self.assertIn("keep-dry off", config_message)
        self.assertIn("smart-dry off (min 2 h, stable 20 min)", config_message)
        self.assertIn("cooldown temperature", config_message)

    async def test_invalid_command_never_reaches_dryer(self) -> None:
        agent, dryer = make_agent()
        with self.assertRaises(ValidationError):
            await agent.dispatch("sunlu_s2.set_program", {"target": 71, "hours": 6})
        with self.assertRaises(ValidationError):
            await agent.dispatch("sunlu_s2.preview_led", {"mode": 10})
        self.assertEqual(dryer.commands, [])

    def test_custom_led_alias(self) -> None:
        self.assertEqual(led_mode("custom"), 9)
        self.assertEqual(led_mode("custom animation"), 9)


class ProtocolTests(unittest.IsolatedAsyncioTestCase):
    async def test_unrelated_moonraker_notification_is_ignored(self) -> None:
        agent, dryer = make_agent()
        await agent._handle_moonraker_message(
            {"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["ok"]}
        )
        await asyncio.sleep(0)
        self.assertEqual(dryer.commands, [])

    async def test_identify_register_and_extension_request(self) -> None:
        with tempfile.TemporaryDirectory() as temp_dir:
            socket_path = str(Path(temp_dir) / "moonraker.sock")
            received_methods: list[str] = []
            extension_sent = False
            extension_result: asyncio.Future[dict[str, Any]] = asyncio.get_running_loop().create_future()

            async def server_client(
                reader: asyncio.StreamReader, writer: asyncio.StreamWriter
            ) -> None:
                nonlocal extension_sent
                try:
                    while True:
                        frame = await reader.readuntil(FRAME_SEPARATOR)
                        message = json.loads(frame[:-1])
                        if message.get("method") == "server.connection.identify":
                            self.assertEqual(message["params"]["type"], "agent")
                            response = {"jsonrpc": "2.0", "result": {"connection_id": 42}, "id": message["id"]}
                        elif message.get("method") == "connection.register_remote_method":
                            received_methods.append(message["params"]["method_name"])
                            response = {"jsonrpc": "2.0", "result": "ok", "id": message["id"]}
                        elif message.get("method") == "connection.send_event":
                            response = {"jsonrpc": "2.0", "result": "ok", "id": message["id"]}
                        elif message.get("id") == 900:
                            if not extension_result.done():
                                extension_result.set_result(message["result"])
                            break
                        else:
                            raise AssertionError(message)
                        writer.write(json.dumps(response).encode() + FRAME_SEPARATOR)
                        await writer.drain()
                        if (
                            not extension_sent
                            and len(received_methods) == len(SunluAgent.MACRO_METHODS)
                        ):
                            extension_sent = True
                            request = {
                                "jsonrpc": "2.0",
                                "method": "sunlu_s2.status",
                                "params": {},
                                "id": 900,
                            }
                            writer.write(json.dumps(request).encode() + FRAME_SEPARATOR)
                            await writer.drain()
                finally:
                    writer.close()
                    await writer.wait_closed()

            server = await asyncio.start_unix_server(server_client, socket_path)
            agent, _ = make_agent(socket_path)
            async with server:
                session = asyncio.create_task(agent._moonraker_session())
                result = await asyncio.wait_for(extension_result, 3)
                await asyncio.gather(session, return_exceptions=True)

            self.assertEqual(received_methods, list(SunluAgent.MACRO_METHODS))
            self.assertEqual(result["mode"], "standby")


if __name__ == "__main__":
    unittest.main()
