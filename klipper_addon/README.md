# SUNLU S2 standalone Moonraker agent

This addon connects Moonraker directly to the custom SUNLU S2 ESP32-S3
controller. The ESP32 remains the thermal controller and the SN8 remains the
fail-safe I/O executor; the agent only uses the same validated REST commands as
the dryer Web UI.

## What it provides

- Full dryer control from Klipper/Mainsail macros: profile selection and edits,
  direct program settings, start/stop, delayed start, keep-dry, fan cooldown,
  sensor calibration, LED preview, PI gains, autotune start/abort/accept/reject,
  and fault clear.
- Per-profile Smart Drying control plus explicit completion reasons in status.
- `DRYER_STATUS` reports live temperature, target, RH, absolute humidity, dew
  point, drying state, heater duty, and safety state in the Mainsail console.
- `DRYER_EVENTS` reports the newest persistent safety warning without changing
  dryer state.
- Disabled-by-default completion and safety-fault hooks can notify or coordinate
  print workflows without ever starting the dryer automatically.
- Direct extension requests for status, configuration, and history, suitable
  for another Moonraker client without requiring MQTT.
- One-second status polling and `notify_agent_event` updates under agent name
  `sunlu_s2`, event `status`.
- No queued control replay: a command fails if the dryer is unreachable.
- An upgrade-safe Mainsail sidebar link opens the existing dryer Web UI in a
  new tab. Its icon uses the same vector glyph as the dryer favicon. The addon
  does not copy, proxy, or recreate that UI.
- Local validation duplicates the firmware's public ranges; the firmware is
  still authoritative and may reject commands that are unsafe in the current
  state.

## Install

On the Klipper host:

```bash
cd klipper_addon
chmod +x install.sh uninstall.sh
./install.sh --dryer-url http://DRYER_IP
```

The installer:

1. copies the dependency-free Python agent to `~/moonraker_sunlu_s2`;
2. writes `sunlu_s2_agent.cfg`, `sunlu_s2_macros.cfg`, and the initial
   `sunlu_s2_hooks.cfg` under
   `~/printer_data/config`;
3. backs up `printer.cfg` before adding the macro and hook includes;
4. adds or updates its entry in Mainsail's `.theme/navi.json`, preserving other
   custom links and backing up an existing file;
5. installs and starts a dedicated systemd service;
6. deliberately does **not** restart Klipper.

Run `RESTART` in Mainsail after checking the files. The installer is idempotent:
an existing agent configuration and hook file are preserved, while the shipped
agent and core macros are updated and backed up. Existing installations using
`sunlu_s2_agent.ini` and `sunlu_s2.cfg` are migrated automatically after
timestamped backups are created.

All user-facing files use Klipper-friendly `.cfg` names so they appear naturally
in Mainsail's configuration editor. Klipper includes `sunlu_s2_macros.cfg` and
`sunlu_s2_hooks.cfg`. `sunlu_s2_agent.cfg` uses INI-style sections internally
but is read exclusively by the Python service.

By default, the sidebar link uses `--dryer-url`. Override it with
`--webui-url URL` if the browser needs a different hostname or reverse-proxy
address. Mainsail currently supports external sidebar links but not arbitrary
third-party iframe pages, so the link opens the original UI with
`target="_blank"` instead of patching Mainsail's compiled frontend.
The installer writes the favicon's 24x24 SVG path into the `icon` property of
the `SUNLU S2` entry in `.theme/navi.json`; Mainsail renders that path through
its normal navigation icon component.

## Everyday macros

```text
DRYER_STATUS
DRYER_EVENTS
DRYER_START PROFILE=PETG
DRYER_STOP
DRYER_PROFILE PROFILE=PLA
DRYER_PROGRAM TARGET=55 HOURS=6 LED=run
DRYER_SAVE_PROFILE INDEX=6 NAME="Custom1" TARGET=60 HOURS=8 LED=default
DRYER_SCHEDULE EPOCH=1788400000
DRYER_CANCEL_SCHEDULE
DRYER_KEEP_DRY ENABLED=1 RH=25 TEMP=45
DRYER_SMART_DRY ENABLED=1 MINIMUM_HOURS=2 STABLE_MINUTES=20
DRYER_COOLDOWN MODE=temp MINUTES=0 TEMP=45 MAX_MINUTES=15
DRYER_PI KP=18.226 KI=0.0563
DRYER_CALIBRATION TEMPERATURE=0.0 HUMIDITY=0.0
DRYER_LED MODE=run
DRYER_AUTOTUNE TARGET=65
DRYER_AUTOTUNE_ABORT
DRYER_AUTOTUNE_ACCEPT
DRYER_AUTOTUNE_REJECT
DRYER_CLEAR_FAULT
DRYER_HOOKS
```

`DRYER_START` without `PROFILE` starts the currently selected profile. Profile
names must match exactly, ignoring letter case; indices 0 through 7 also work.
LED values are `off`, `bounce` (`default`), `orbit` (`run`), `reverse`,
`comet`, `heat`, `time`, `halves`, `solid`, or `custom`. The custom frames are
created and stored through the dryer Web UI. Cooldown mode is `time` or `temp`.
Clicking any other parameterized macro without arguments is read-only and
prints the relevant current status or configuration. Supplying only some of a
required parameter set still raises an error instead of guessing values.

Autotune remains intentionally explicit: accepting or rejecting its proposal
is a separate macro. The agent never starts drying or accepts a tune on its own.

## Completion and fault hooks

`sunlu_s2_hooks.cfg` is deliberately user-owned and is never overwritten during
an upgrade. Both hooks are initially disabled. Inspect or change them at runtime:

```text
DRYER_HOOKS
DRYER_HOOKS COMPLETION=1 FAULT=1
DRYER_HOOKS COMPLETION=0 FAULT=0
```

Runtime choices reset when Klipper restarts. To enable a hook persistently,
change its default variable from `0` to `1` in `sunlu_s2_hooks.cfg`, then add the
desired notification or workflow G-code inside the matching hidden hook macro.
The shipped action only writes an informational console message. Old events are
baselined after an agent restart and missed events are not queued for later.

## Moonraker extension API

The connected agent appears as `sunlu_s2` at
`GET /server/extensions/list`. A client can call:

- `sunlu_s2.status`, `sunlu_s2.events`, `sunlu_s2.config`, `sunlu_s2.history`
- `sunlu_s2.start`, `sunlu_s2.stop`, `sunlu_s2.select_profile`
- `sunlu_s2.set_program`, `sunlu_s2.save_profile`
- `sunlu_s2.schedule`, `sunlu_s2.cancel_schedule`
- `sunlu_s2.set_keep_dry`, `sunlu_s2.set_smart_dry`, `sunlu_s2.set_fan_cooldown`
- `sunlu_s2.set_pid`, `sunlu_s2.set_calibration`, `sunlu_s2.preview_led`
- `sunlu_s2.autotune_start`, `_abort`, `_accept`, `_reject`
- `sunlu_s2.clear_fault`

Example:

```bash
curl -sS -X POST http://printer.local:7125/server/extensions/request \
  -H 'Content-Type: application/json' \
  -d '{"agent":"sunlu_s2","method":"sunlu_s2.status","arguments":{}}'
```

Control arguments match the macro names in lowercase. The response is the
fresh dryer status JSON. The agent removes the SSE token from configuration
responses.

## Diagnostics and removal

```bash
systemctl status moonraker-sunlu-s2
journalctl -u moonraker-sunlu-s2 -f
./uninstall.sh
```

Uninstall preserves `sunlu_s2_macros.cfg`, `sunlu_s2_hooks.cfg`,
`sunlu_s2_agent.cfg`, and the timestamped backups under `.sunlu_s2_backups`. It
removes the include lines and service; run `RESTART` afterward when convenient.


### Optional controller command key

If enabled during dryer setup, add `command_key` to the agent configuration
under `[dryer]`. Restrict access to that file. The agent sends the key in
the X-Dryer-Key header on command requests. Read-only polling still works
without a key. HTTP traffic is unencrypted.
