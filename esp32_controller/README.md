# ESP32-S3 main-brain controller

This PlatformIO/Arduino project turns an ESP32-S3 into the main controller for
the SUNLU S2. The connected chip is revision 0.2 with 4 MB embedded flash and
2 MB embedded PSRAM. The stock SN8F5703A remains on the board as a fail-safe
raw-I/O executor. The directory name is retained from the earlier C3 prototype.

## Responsibilities

The S3 owns sensor conversion, display smoothing, the run state machine,
profiles, countdown, scheduling, keep-dry logic, thermal PI control, step-response autotune,
session history, Wi-Fi, OTA, API, and the live webpage. The
SN8 samples raw ADC/button data, renders commanded UI state, executes outputs,
and independently blocks unsafe or stale heater commands.

## Features

- local-network control page with a responsive neo-industrial UI;
- Server-Sent Events on port 81 for live updates without polling;
- live temperature, humidity, and heater-duty graph plus absolute humidity,
  dew point, a 15-minute moisture trend, and a descriptive drying state;
- eight persistent named profiles in one compact Programs table;
- independent Start/Stop and Edit actions, an inline editor that closes after
  Save or Cancel, LED-mode preview, and command feedback;
- nine per-profile S3-generated LED-ring presets with transient preview; the
  fixed LCD maps extended modes to its existing Run indicator;
- one single-choice profile selector for delayed start plus live
  schedule/autotune progress;
- delayed start and humidity-triggered keep-dry with RH hysteresis;
- time- or temperature-based fan cooldown with a maximum-time safety cap;
- optional per-profile Smart Drying that requires a settled temperature, a
  minimum runtime, and a sustained plus/minus 0.20 g/m3/h moisture plateau;
- per-profile after-completion keep-dry and fan-cooldown behavior, with the
  timer acting as a deadline once the countdown starts;
- current-session samples, twelve persistent summaries, and a checksum-validated
  LittleFS ring containing the five newest complete session traces;
- saved-session graph selection, comparison overlays, and per-session CSV export;
- thermal PI with conditional anti-windup, configured gains, and a
  one-second update cadence;
- one-way fixed-duty sTune step test that identifies process gain, dead time,
  and thermal time constant, then proposes conservative PI gains without
  overwriting the working controller;
- raw ADC, link age, SPI transaction/CRC/sequence/abort counters, SN8/S3
  uptime, Wi-Fi RSSI, fault, and reset diagnostics;
- warning-only Safety Diagnostics for thermal-response, target-plateau,
  heater-off rise, sensor plausibility, over-temperature, SN8 fault, and link
  loss, with a persistent 32-event ring;
- a persistent 16-record black-box ring with four 10-second pre-event snapshots
  for Wi-Fi/SN8 transitions, resets, timing gaps, protocol errors, SSE stalls,
  safety warnings, and commanded-versus-executed output mismatches;
- a Prometheus text endpoint and importable Grafana dashboard for thermal,
  drying, actuator, SPI, network, memory, safety, and black-box telemetry;
- persistent temperature and RH calibration offsets, firmware/build/schema
  diagnostics, configuration backup/restore, and completion/fault alerts;
- native ESP-IDF dual-slot OTA recovery with delayed live-health confirmation,
  automatic first-boot rollback, and an idle-only manual recovery action;
- optional MQTT 3.1.1 on a dedicated Core-0 worker, with retained state,
  Last-Will availability, a bounded command queue, and Home Assistant device
  discovery;
- local-network REST endpoints with optional command key;
- tokenized Server-Sent Events; and
- password-authenticated ArduinoOTA.

## Wiring

| Signal | Connection |
|---|---|
| CS | S3 GPIO10 -> SN8 pin 4/P0.2/INT1 |
| CLK | S3 GPIO11 -> SN8 pin 5/P0.3 |
| MISO | SN8 pin 12/P1.2 -> S3 GPIO12 |
| MOSI | S3 GPIO13 -> SN8 pin 17/P1.7 |
| Reference | common GND |

The direct signals are 3.3 V. There are no series resistors because the
enclosure has no usable clearance. All four S3 pins are inputs before link
startup and during setup/OTA. GPIO10-GPIO13 are ordinary non-strapping pins on
the S3-Zero-class board. Power the S3 through
5 V/VBUS from a properly rated 24-to-5 V converter; do not feed a raw compact
24-to-3.3 V module into the S3 3.3 V rail. The stock low-voltage supply was
insufficient for Wi-Fi, and two underspecified compact buck modules failed.
See [PROTOCOL.md](PROTOCOL.md) for the complete v3 process-image map and SN8
safety gates.

## Local Web UI and API

Open `http://sunlu-s2-s3.local/` or the configured IP. The page and read endpoints are open on the local network. Commands other than Stop require the X-Dryer-Key header if enabled during setup.
The password stored in S3 NVS protects ArduinoOTA only. A generated
32-character token is retained for the separate live-stream port.

Local endpoints:

- `GET /api/status`
- `GET /api/config`
- `GET /api/history`
- `GET /api/history/session?id=ID`
- `GET /api/history/csv?id=ID` (`id=0` exports the current in-memory run)
- `GET /api/safety/events`
- `GET /api/black-box`
- `GET /api/mqtt/discovery` (generated Home Assistant discovery JSON)
- `GET /metrics` (Prometheus text exposition format)
- `POST /api/command`

Command actions include `pause`, `resume`, `recover`, `discard`, `start`, `extend`,
`stop`, `profile`, `program`, `save_profile`, `schedule`, `cancel_schedule`,
`keep_dry`, `fan_cooldown`, `mqtt`, `pid`, `preview_led`, `autotune`, `abort_autotune`,
`accept_autotune`, `reject_autotune`, and `clear_fault`. All numeric
arguments are range checked. The browser first loads config/history, then uses
the tokenized SSE stream at `http://DEVICE:81/events?token=TOKEN`.

The `schedule` action takes a Unix timestamp in `value` and an optional
program `index` from 0 to 7. A request without an index uses the current
program. Schedule changes that would interrupt an active run are rejected.

The `keep_dry_limits` action saves the shared humidity setpoint (`rh`, 5–80)
and holding temperature (`temp`, 35–60 °C). The program editor controls
whether keep-dry runs after completion and how the fan cools down for each
program. Existing clients can still use `keep_dry` and `fan_cooldown`.

Prometheus should scrape `/metrics` every 10 seconds. The endpoint reports
controller/environment values, actual and commanded outputs, SPI and timing
counters, network health, heap/stack headroom, safety state, and persistent
black-box totals. Import the repository-root `grafana.json` and select the
Prometheus datasource; `PROMETHEUS.md` contains a complete scrape example.

`/api/black-box` returns the newest 16 anomaly records from a separately
versioned, checksum-protected NVS blob. Each event contains the exact trigger
snapshot and up to four earlier snapshots at 10-second spacing. The control
task only copies an event into a bounded FreeRTOS queue. NVS writes and JSON
generation stay on the network core, outside the 50 Hz SPI/control path.

New traces keep the first point and the newest reading. At capacity the
controller doubles the interval from 10 to 20 seconds, then 40 seconds and
so on. Use the elapsed timestamps in CSV files. The graph can miss brief
peaks. Summary metrics and the Smart Dry window use independent readings.
Existing saved traces are unchanged.

Completed sessions are written once, at Stop/completion, to limit flash wear.
Each stored header and sample body has its own checksum; incomplete or corrupt
slots are ignored. The five saved traces (up to 720 adaptive samples per session)
rotate independently from the twelve
small NVS summaries, so older sessions remain visible as `Summary only` after
their sample slot has been reused. A saved sample contains elapsed time,
temperature, RH, absolute humidity, dew point, settled moisture trend, drying
state, heater duty, and both raw ADC values.

At session end the controller queues a snapshot for the storage worker. The
worker retries failed writes outside the SPI control lock. Until it catches up,
the session summary can appear before its saved trace. Diagnostics are exposed
in `/api/status` under `session_storage`. Both `pending: 0` and
`completion_pending: false` indicate that it has finished writing. The
controller refuses new starts if both snapshot slots are occupied.

## Session insights

`2026.09.05-session-insights-v1.1` adds a `metrics` object to status/SSE,
current history, saved summaries, and stored-session JSON. The Web UI shows
an initially collapsed Session insights section with selected/comparison values
and signed differences, including summary-only
entries. CSV keeps its existing sample columns and is disabled without a trace.

Metrics accumulate once per second plus session start/end, independently of the
rolling graph. Twelve whole-run results persist in a separate versioned,
checksum-protected `insights-v1` NVS blob, written only when a session ends.
The settings schema, legacy 16-byte summary format, LittleFS trace format, and
sample/CSV layouts remain unchanged for rollback compatibility. Each extra
result is matched to the entire legacy summary, so unmatched or invalid records
fall back to legacy presentation without altering settings/history.

- Peak: highest valid observed temperature; overshoot: max(0, peak − target).
- Time to target: first observed temperature at or above target, seconds from
  session start. A genuine zero is distinct from JSON `null` (unavailable).
- Settling: start of the first continuous 300 seconds within ±0.8 °C, reported
  only after that interval completes. A later disturbance does not erase the
  first qualifying interval.
- Mean holding duty: trapezoidal time-weighted duty in percent, only between
  observations in confirmed settled periods after the initial five minutes.
  `holding_s` reports the time actually included. Invalid readings or gaps over
  five seconds reset the stability window and are excluded from duty integration.
- Start/end RH and absolute humidity use the first/last valid readings. Absolute
  humidity change is end minus start in g/m³. This is air telemetry, not a
  measurement of water removed from filament.
- Final moisture trend uses the existing settled humidity regression and clears
  when readiness is lost; a previous valid trend is never carried forward.
- Settling uses the complete uninterrupted in-band sample sequence instead of
  requiring an exact 300-second pair. Normal 10/11-second sample jitter is
  accepted. An invalid sensor reading, an out-of-band temperature, a repeated
  timestamp, or a history gap over 20 seconds restarts the five-minute window.
- The descriptive state enters moisture-releasing/venting beyond ±0.50 g/m³/h
  and returns to humidity-stable after crossing ±0.35 g/m³/h. This hysteresis
  affects only the label; the numeric trend and Smart Dry threshold are unchanged.
- Any target change during a run suppresses overshoot, target/settling timings,
  holding duty, and trend for that run. Autotune/keep-dry sessions also omit these
  normal-drying metrics. The original profile name is retained for identification.
- Older sessions have `source: "legacy"`: RH endpoints and estimated absolute
  humidity from saved temperature/RH endpoints, with other values `null`.
  No whole-run peak or timings are inferred from a potentially truncated trace.
- `has_gaps` marks incomplete observations; displayed endpoints are the last valid
  readings in that case. Summaries still save only on normal Stop/completion;
  power-loss recovery of an unfinished session is not implemented.

Host validation:

```sh
c++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined scripts/test_session_metrics.cpp -o /tmp/sunlu-session-metrics-test
/tmp/sunlu-session-metrics-test
```

A real supervised loaded run and subsequent restart are still required to accept
thermal values and the new metrics' NVS round trip on hardware. Existing legacy
history preservation is verified separately during the installation OTA.

## Network/control timing isolation

Since `2026.09.05-settling-window-v1.5`, controller ticks, LED generation, and
20 ms SPI process images in a dedicated priority-2 Core-1 FreeRTOS task. Arduino's
network loop handles HTTP, SSE, OTA, Wi-Fi retry, and MQTT publication. A recursive
mutex protects controller/link snapshots and mutations. API response bodies are
prepared under that mutex, then sent after releasing it; HTTP parsing and slow
socket sends never hold the controller mutex. MQTT publication uses a copied
settings snapshot. OTA callbacks pause the control task and release SPI pins
under the same mutex, preserving the independent SN8 timeout and rollback rules.

SSE request headers are parsed incrementally (1536-byte cap) with a **100 ms**
application deadline. No `WiFiClient::setTimeout(100)` call is used: that API takes
seconds in this core. Outgoing SSE data uses partial non-blocking socket writes,
keeps only the newest queued event, and disconnects only after five seconds
without write progress. An incomplete or unauthorized candidate does not replace
a healthy stream. The existing 1 s event cadence, browser retry, and 5 s UI error
grace remain intact. Every event carries the latest sample so a delayed client
can catch up correctly after coalescing.

Wi-Fi modem sleep is disabled to avoid beacon-sleep latency around that deadline.
Core auto-reconnect is enabled and runtime reconnect attempts back off from 5 to
30 s, without restarting the controller or rewriting credentials. Initial boot
connection/setup-portal behavior is unchanged. AP-restart recovery still needs
an actual AP outage test; do not restart the user's shared AP without permission.

OTA fallback verification/description are cached at boot and confirmation, and
refreshed after an upload error. `esp_ota_check_rollback_is_possible()` validates
flash and caused repeated 100-175 ms pauses when called on every status request.
**Never restore that call to the status path.** Manual rollback still performs
fresh validation. One boot-confirmation pause may be visible in timing counters.

The five stored-session headers are cached after the boot-time LittleFS scan and
updated after a session is committed. History and comparison requests therefore
do not repeatedly open every session file. Full trace samples remain read from
LittleFS and checksum-validated. This removed the reproducible 100-134 ms SPI
gaps that occurred once per full-history request before v1.4.

Status exposes `control_timing` (maximum SPI gap, gaps over 100/250/1500 ms,
control-stack headroom and heap), `network_recovery` (deadlines/retry counters),
and `executor_outputs` (SN8 fan, duty, LED word, and link age readbacks). Safety
timeouts and actuator gating are unchanged; independent timer/SPI electrical
errors must not be hidden by relaxing those safeguards.

Validation commands (network stress refuses an active dryer):

```sh
c++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined scripts/test_network_deadline.cpp -o /tmp/sunlu-network-deadline
/tmp/sunlu-network-deadline
python3 scripts/test_network_live.py --host DRYER_IP
python3 scripts/verify_live.py --host DRYER_IP
```

## MQTT and Home Assistant

MQTT is disabled by default. Configure the broker host/IP, port, optional
username/password, base topic, and Home Assistant discovery prefix in the Web
UI. The password is stored in the S3's local NVS; the REST API returns only
`password_set`, never the password itself. This first implementation uses
ordinary local-network MQTT on port 1883, not TLS, so keep it on a trusted LAN
and use a dedicated broker account where practical.

The controller publishes:

- retained JSON state to `<base>/state` once per second while connected;
- retained online/offline availability to `<base>/availability`, including an
  MQTT Last Will for unexpected disconnects; and
- one retained Home Assistant device-discovery document at
  `<discovery>/device/<device-id>/config`.

Home Assistant receives temperature, humidity, absolute humidity, dew point,
moisture trend, drying state, heater duty, remaining time,
mode, fan/cooldown/fault state, safety-warning state, the latest safety event,
profile selection, target and duration numbers, and Start/Stop buttons. Commands arrive below `<base>/set/` (`start`, `stop`,
`profile`, `target`, and `duration`). MQTT callbacks never call the dryer
controller: they place validated commands into an eight-entry FreeRTOS queue,
which the normal Core-1 control loop drains. The MQTT TCP worker is pinned to
Core 0. Changing the base/discovery topic removes the old retained discovery
document and marks the old device unavailable before reconnecting.

## Safety Diagnostics v1

The ESP32-S3 adds a warning-and-evidence layer above the existing hard safety
architecture. It records only a condition's transition into warning, so a
long-lived fault does not repeatedly wear flash. The newest 32 events survive
reboots in a versioned, checksum-validated NVS record and include time, uptime,
mode, temperature, target, heater duty, and the SN8 fault code.

The checks deliberately use long dwell windows suitable for this slow thermal
plant: five minutes for a high-duty heater with no useful rise, twenty minutes
before declaring a full-power target plateau, and ten minutes before treating
a heater-off rise as unexpected. Short sensor-range faults are debounced, while
large one-sample temperature jumps, the ESP32's 78 C stop, SN8 faults, and a
lost live SN8 link are reported directly. These diagnostics do not authorize
or drive the heater. The SN8 still independently applies its sensor validity,
fan, 80 C, target-plus-10 C, heartbeat, CRC, and 1.5-second link-timeout gates.

## Build and offline verification

```sh
cd esp32_controller
pio run -e ota
python3 scripts/verify_firmware.py
python3 scripts/verify_monitoring.py
c++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined scripts/test_black_box.cpp -o /tmp/sunlu-black-box-test
/tmp/sunlu-black-box-test
```

The installed `2026.09.06-streaming-sse-v3` OTA image uses 78,068 bytes RAM
and 1,047,549 bytes application flash. Its 1,047,920-byte OTA BIN SHA-256 is
`3435679840254a64d4e7888427a751c5d2c92ec38ada8120dd6c6aebbbd4a6c8`.
It is OTA-valid on the real dryer; both monitoring endpoints and repeated
scrapes passed without new SPI errors or control gaps.

The previous ESP32-S3 settling-window v1.5 build from 2026-09-05 uses 71,188
bytes RAM and 1,026,825 bytes application flash. Its 1,027,184-byte
OTA BIN SHA-256 is
`7075cfaf291bdc75679e86b2ef020320bb7d2f7b7fce5506ab4179519734f9fc`.
The Web UI embeds `assets/sunlu_s2_favicon.svg` as a data URL, avoiding a
separate HTTP asset request on the microcontroller.
The verifier cross-checks protocol sizes/version, CRC/sequence framing,
actuator-heartbeat margin, OTA high-impedance behavior, local SN8 safety gates,
SSE/local API/OTA separation, profiles, history, scheduling, keep-dry hysteresis, deterministic safety diagnostics and persistence,
autotune source invariants, MQTT command isolation, secret-safe configuration,
Last-Will availability, and Home Assistant discovery.

## Live verification

```sh
python3 scripts/verify_live.py --host sunlu-s2-s3.local
```

This proves the page and local REST endpoints are reachable without credentials,
the tokenized SSE server emits live JSON, the SN8 is online with plausible raw
ADC data, and the config/history/diagnostic schemas are live. With the 24 V
load supply physically absent, the controlled command exercise additionally
checks persistence, scheduling, Start/Stop, session recording, and autotune
start/abort:

```sh
python3 scripts/verify_live.py --host sunlu-s2-s3.local --exercise
```

## USB and OTA uploads

The first installation uses environment `usb`; later uploads use `ota`:

```sh
~/.platformio/penv/bin/pio run -e usb -t upload --upload-port /dev/cu.usbmodemXXXX
~/.platformio/penv/bin/pio run -e ota -t upload
```

The actual password is in ignored `include/local_secrets.h`. The project helper
loads it without printing it and binds the OTA invitation to the Mac's Wi-Fi
interface, which is required when Wi-Fi and Ethernet share the same subnet.

During OTA the S3 stops SPI and makes GPIO10/GPIO11/GPIO12/GPIO13 inputs. The SN8
executor therefore removes heater authority after 1.5 seconds and applies its
cooldown.

## Thermal PI and step-response autotune

Plain PI computes heater duty from the first heating sample. It uses the
filtered temperature and configured Kp and Ki once per second. Output is
limited to 0–255, and conditional anti-windup limits further integration at
the actuator bounds. The integral starts at zero each session and resets
when heat demand ends. The status API reports the accumulated correction as
`pid.integral_duty`, with `pid.correction` showing the proportional term.
Existing saved PI gains use the same settings schema.

Autotune uses sTune's open-loop inflection-point identification. It applies one
fixed estimated holding duty rather than repeatedly switching between full
power and off, then measures process gain, dead time, and time constant. A
moderate IMC-style conversion uses a closed-loop time constant of one-quarter
the measured plant time constant (never less than three dead times or 60 seconds)
and produces PI gains with Kd = 0 because the
dryer's quantized slow sensor makes derivative control counterproductive. The
dashboard calls the requested operating point `Tuning target` and shows why
`Start autotune` is unavailable when the dryer is busy or too warm. It
initializes the target from the selected program and exposes the
settling/step-test phase, elapsed time, and
actual fixed step duty, and labels the normal
controller card as `Autotune output` during identification. A valid model
becomes a RAM-held proposal: current and proposed Kp/Ki plus K, L, tau, and
lambda are displayed together. The active gains and flash settings remain
unchanged until `Accept proposed gains`; `Reject proposal` discards it. A reboot
also safely discards an unaccepted proposal.

Run autotune only with 24 V, fan/heater connected, unobstructed airflow,
continuous supervision, an independent temperature reference, and an
immediately available physical disconnect. Start autotune from standby when
the dryer is at or below 35 °C and at least 15 °C below the tuning target.
Autotune settles at zero heater output for five
minutes, allows 45 minutes for model identification, and has a 55-minute
overall timeout. It also aborts if local temperature reaches the lower of
75 C and target plus 10 C. The SN8's
80 C, target-plus-10 C, fan, sensor, heartbeat, and link-timeout gates still
apply independently.


## Using the dashboard

On first visit, check the reported readings, choose your appearance and
review the selected program. Reopen the guide under Dryer settings. The
guide runs after Wi-Fi provisioning and performs no output tests.
Customize changes this browser's accent, initial graph range and air
insights. The diagnostic download uses selected status and black-box
fields. Review sensor values, counters and event codes before sharing.

By default the countdown begins immediately. For a timed web start, check
Start countdown at target (`action=start&at_target=1`). The countdown
starts when temperature first reaches the target or 90 minutes after start,
whichever comes first. Later dips do not pause it. Scheduled, physical and
MQTT starts retain their existing timing. Smart Dry measures minimum time
from session start and may finish before the displayed timer deadline.
The deadline uses the browser clock and excludes cooldown and keep-dry.

During timed drying, `action=extend&value=15` adds 15 minutes. Values of
30 and 60 are also supported. Requests over 99 hours remaining are rejected.
Changing program or duration replaces the current timer. Extensions do not
change saved programs or reset Smart Dry progress.


## Run controls and recovery

Pause is available during drying. It clears heat demand, starts normal fan
cooldown and freezes the active timer. The graph continues in wall time.
Resume requires a healthy, fresh link. Smart Dry waits for fresh settled
readings. Stop ends the session, even while paused.

On restart a valid interrupted drying checkpoint offers Resume drying or
Discard. Verify the spool, target and remaining time first. Recovery starts
a new session with the saved program slot, target and remaining seconds.
The graph and Smart Dry settling window start over. The warm-up delay is
not repeated. Untimed runs remain untimed. Checkpoints are written outside
the control mutex at run changes and roughly every five active minutes.
Interrupted or failed writes can leave an older checkpoint. The dashboard
reports failed writes. Recovery never starts heat automatically.

Schedules require a synchronized clock, a future time and a healthy start
within 60 seconds of the scheduled time. Stop cancels a pending schedule.
Restore preflights the backup before sending settings and requires standby.
Writes are sequential. Check for partial changes after network failures.

## Dashboard preferences and statistics

Customize saves the name, layout, cards, section order, language, chart
colors, display units, initial graph range and theme schedule in this browser.
Night mode uses local browser time from 20:00 to 07:00. Live temperatures
and graph readings can display °F. Configuration, CSV and API use °C.
Advanced shows the last 120 updates of requested and executed duty.
Fullscreen falls back to a focused view if browser fullscreen is unavailable.

The session timeline stores up to 32 markers, keeping the start and latest
31 events. Select a marker to zoom around it. Earlier firmware has no markers.
Lifetime totals start with this version. Drying time excludes pauses. Fan
time and heater equivalent full-power time use commands, sampled each second.
The optional energy estimate multiplies equivalent heater hours by user-entered
watts. It excludes other loads. Completed runs count timer and Smart Dry
finishes by profile slot. Warm-up averages include runs reaching unchanged
targets. Old sessions are not included retroactively.

Status includes a build ID from the first eight ELF SHA-256 bytes. Use the
full SHA256SUMS file for download integrity. With a command key configured,
the optional live command exerciser reads SUNLU_COMMAND_KEY from the environment.
