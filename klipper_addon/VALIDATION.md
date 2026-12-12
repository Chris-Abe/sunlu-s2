# SUNLU S2 Moonraker addon validation

## Host-side tests

Run from the project root:

```bash
PYTHONPATH=klipper_addon \
  python3 -m unittest discover -s klipper_addon/tests -v
bash -n klipper_addon/install.sh \
  klipper_addon/uninstall.sh
```

The ten tests cover:

- all dryer control actions and their REST argument mappings;
- PI-only behavior (`kd=0`);
- rejection before I/O for invalid ranges;
- configuration/history queries and SSE-token redaction;
- Moonraker Unix-frame identification, all 21 remote registrations, agent
  events, calibration, and extension request responses;
- ignoring unrelated Moonraker notifications; and
- dependency-free Mainsail console responses.
- navigation-file upsert behavior, preservation of unrelated links, and the
  shared SUNLU favicon glyph.
- one-shot completion/fault transition dispatch with startup baselining; and
- disabled, user-owned hook defaults plus upgrade preservation.

## Installed-host validation — 2026-09-02

Target: test Klipper host, Moonraker `v0.10.0-19-g1ed102e`, Python 3.11.2.

Passed:

- `moonraker-sunlu-s2.service` enabled and active;
- legacy `sunlu_s2_agent.ini` and `sunlu_s2.cfg` migrated to the clearer
  `sunlu_s2_agent.cfg` and `sunlu_s2_macros.cfg` names; the agent configuration
  matched its timestamped pre-migration backup byte-for-byte;
- the systemd service reads only `sunlu_s2_agent.cfg`, while `printer.cfg`
  includes only `sunlu_s2_macros.cfg`; the two legacy live files are absent;
- Moonraker extension list contains one `sunlu_s2` agent;
- extension request `sunlu_s2.status` returns fresh dryer state;
- Klipper parses `sunlu_s2_macros.cfg` and returns to `ready` with no warnings;
- all 19 public `gcode_macro DRYER_*` objects are registered;
- `DRYER_STATUS` returns a live human-readable line in the G-code console;
- `DRYER_STATUS` includes live absolute humidity, dew point, and drying state;
- `DRYER_STATUS` includes the current safety state and `DRYER_EVENTS` is a
  read-only query for the newest persistent warning;
- all nine parameterized macros are read-only when invoked without arguments;
  they report the applicable runtime or configuration values instead of
  raising an error;
- incomplete parameter groups still fail in Klipper before any dryer I/O;
- Mainsail renders the custom `SUNLU S2` sidebar link with the original dryer
  Web UI URL, shared favicon glyph, and `target="_blank"`; clicking it loads the
  original UI in a new browser tab;
- `DRYER_PROFILE PROFILE=PETG` completes through the real command path while
  PETG is already selected;
- dryer remains standby, heater 0, fan off, and SN8 fault 0.

Two failures were deliberately retained as regression evidence in the system
journal/G-code store but are fixed in the shipped sources:

1. The first agent accepted broadcast `notify_*` messages as commands, causing
   a console-response loop. Dispatch now accepts only `sunlu_s2...` methods and
   the regression is unit-tested.
2. The first installer appended its include after Klipper's generated
   `SAVE_CONFIG` block, temporarily hiding saved bed PID values. The unmodified
   pre-install backup remained available, the include was moved before the
   marker, and Klipper returned to `ready`. The installer now removes any old
   addon include and deterministically reinserts it before the marker.

The first console helper also exposed two assumptions during live QA: this
printer does not load Klipper's optional `[respond]` module, and G-code command
names cannot contain a digit in the middle. The final helper is the hidden
`_SUNLU_RESPONSE` macro using built-in `action_respond_info()`.

Mainsail 2.17's supported custom-navigation file can add external links but
cannot register arbitrary third-party iframe routes. The installed integration
therefore uses `.theme/navi.json` rather than modifying Mainsail's compiled
frontend. The dryer response has no frame-blocking header, so a separate
wrapper would technically work, but it would add no useful behavior over the
verified direct link.

The favicon/sidebar update was browser-validated after the S3 OTA. The live
dryer page exposes an embedded `image/svg+xml` icon containing the shared path,
Mainsail renders the same path in its navigation component, neither page logged
warnings/errors, and clicking the sidebar item opened a new `SUNLU S2` tab at
the dryer URL.

## Remaining supervised acceptance

Do not automate this gate. With a person at the dryer:

1. run `DRYER_STATUS`;
2. run `DRYER_START PROFILE=PETG`;
3. confirm the physical fan starts and status reports `drying` with non-zero
   heater output;
4. run `DRYER_STOP`;
5. confirm heater output returns to zero and the configured fan cooldown behaves
   normally.

## Safety Diagnostics update — 2026-09-04

- Agent `0.3.0` was installed and active on the test Klipper host.
- The installed macro file contains 19 public `DRYER_*` macros, including the
  new read-only `DRYER_EVENTS` query.
- Moonraker lists the updated agent and live extension requests for
  `sunlu_s2.status` and `sunlu_s2.events` both pass; the latter returned zero
  active warnings and an empty persistent event log.
- The Klipper restart read the new macro file without a configuration error.
  The printer's main MCU serial device was initially absent, then returned and
  Klipper reached `ready` without another addon change.
- Klipper exposed all 19 public macro objects. Real console execution passed:
  `DRYER_STATUS` reported the live idle state with `safety ok (last none)`, and
  `DRYER_EVENTS` reported zero active warnings and no recorded events.
- The final unchanged-state check found Klipper ready, the addon service active,
  no recent addon warnings, and the dryer still in standby with heater/fan off
  and SN8 fault 0.

## Smart Drying update — 2026-09-04

- Agent `0.3.0` and `DRYER_SMART_DRY` are installed; Klipper restarted cleanly
  to `ready` and lists all 19 public macros.
- Real `DRYER_STATUS` execution reports the new persisted completion reason.
- The update was checked read-only: the dryer remained in standby with heater
  and fan off, SN8 fault 0, and the saved PETG/PI configuration intact.

## Calibration update — 2026-09-04

- Agent `0.4.0` is installed and registered; Klipper restarted to `ready` and
  exposes all 20 public `DRYER_*` macros.
- Parameterless `DRYER_CALIBRATION` returned the live neutral offsets read-only:
  `0.0 C / 0.0% RH`.
- The dryer remained in standby with heater/fan off and SN8 fault 0.

## Workflow hooks update — 2026-09-05

- Agent `0.5.0` is installed and registered with all 21 remote extension
  methods; the configuration now contains 21 public `DRYER_*` macros.
- `sunlu_s2_hooks.cfg` was created with completion and fault hooks disabled. The
  installer preserves this user-owned file on future upgrades.
- Ten local tests pass, including initial-sequence suppression, one-shot newer
  event dispatch, safe token handling, disabled defaults, and installer
  preservation. Both shell installers also pass syntax checking.
- Klipper parsed the new include without a configuration error. Its main MCU USB
  serial device was briefly absent after restart; once it returned, Klipper
  reached `ready` and exposed all 21 public macros plus the hidden hook helpers.
- A harmless live console test confirmed the initial off/off state, enabled both
  hooks, produced the expected synthetic completion and warning responses, then
  restored and reconfirmed off/off.
- The Moonraker agent remained active, and the live dryer remained online in
  standby with heater 0, fan off, and SN8 fault 0 throughout.

## LED presets update — 2026-09-05

- Agent `0.6.0` is installed and registered. Klipper returned to `ready` with
  the unchanged 21 public macros.
- Every extended `DRYER_LED MODE=...` name passed through the real Mainsail
  command path: bounce, orbit, reverse-orbit, comet, heat, time, halves, solid,
  and off.
- The firmware's OTA health gate passed on the real dryer; it remained in
  standby with heater/fan off, a fresh SN8 link, and no fault.

## Custom LED source update — 2026-09-05

- Agent `0.6.1` accepts `custom` and `custom-animation` as LED mode 9;
  eleven host-side tests and shell/Python syntax checks pass.
- The user confirmed a safe restart window. The idempotent installer created
  timestamped `20260905_225957` backups, preserved the exact
  `sunlu_s2_hooks.cfg` and `sunlu_s2_agent.cfg` hashes, installed source
  hashes matching the local package, and restarted the dedicated agent.
- The agent registered as `0.6.1` with 21 Moonraker methods. Klipper accepted
  `RESTART`, returned to `ready`, and exposed all 21 public `DRYER_*` macros.
- A live `sunlu_s2.preview_led` request with `custom-animation` produced three
  distinct patterns from the saved custom animation. The preview expired
  normally with the dryer in standby, heater/fan off, SN8 fault and CRC errors
  zero, and no new SPI gap over 100 ms.
- A later check found Klipper in `shutdown` because its configured main CH340
  serial path was temporarily absent; Cartographer was still enumerated. All
  three services remained active, the v0.6.1 agent stayed registered, and ten
  consecutive live dryer status requests passed. After the user restored the
  printer, both serial devices enumerated, Klipper returned to `ready`, v0.6.1
  remained registered, and all 21 public macros were present. The interruption
  was an operational printer-power/USB event, not an addon installation failure.
