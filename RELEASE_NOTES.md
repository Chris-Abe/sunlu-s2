# Release notes

## v1.2.0 — candidate

- Lifetime drying hours now include warm-up and active drying. Pauses and
  fan-only cooldown do not count. The fix applies going forward. It leaves
  saved sessions intact and does not reconstruct earlier missing hours.
- Controller builds strip local home and project paths from compiler file
  names. Check the build ID when comparing two v1.2.0 candidates.

- Pause and resume preserve the current trace. Interrupted drying offers a
  manual restart from the latest checkpoint. Heating never resumes from a
  checkpoint without an explicit request.
- Active program name and LED edits preserve temporary timer extensions.
  Missed schedules expire after 60 seconds. Restore checks all profiles first.
- Add an optional HTTP command key, stale-data warning and ELF build ID.
- Add saved timeline events, lifetime counters, chart zoom and a browser-local
  choice of layouts, units, colors, language, section order and night mode.
- Validate on hardware before publishing. Exercise cooldown, pause, power
  interruption, recovery, NVS writes, timing counters and upgrade persistence.

## v1.1.0

- Completion and safety alerts appear on the connected dashboard. The browser
  notification permission button has been removed.

- Full-session graphs preserve warm-up and the latest reading across long
  runs. Older saved traces retain their original coverage.
- Timed web starts can wait for target temperature for up to 90 minutes.
  Add 15, 30 or 60 minutes to the current timer without editing the program.
- The dashboard shows local timer end time and live Smart Dry conditions.
- A first-visit guide checks telemetry and introduces program settings.
  Customize accent color, initial chart range and air insights per browser.
- Diagnostics exports a JSON report with selected counters and event codes.

- Stop clears a pending delayed start. Cancel the schedule before starting
  autotune. The controller now enforces this for API clients too.

- Plain PI controls the heater from cold start, with anti-windup and no
  persistent holding-duty table. Existing PI gains and optional supervised
  autotune remain available.
- The ESP32 allows 30 µs between chip select and the first SPI clock edge.
  The 100 kHz clock, 50 Hz polling, and SN8 executor interlocks are unchanged.
- Session traces, summaries, and completion records now save outside the
  SPI control lock. The storage worker retries failed writes and reports
  progress under `session_storage` in `/api/status`.
- If power is lost after a trace is committed but before its ID is written
  to NVS, the controller recovers the latest ID from the saved trace headers.
- Scheduling a start while the dryer is running is rejected. Cancelling a
  schedule leaves any active session or fault state intact. Drying and
  autotune starts require fresh, fault-free SN8 telemetry.
- OTA starts only with a configured password. The setup page requires one on
  first provisioning and can retain an existing password during Wi-Fi setup.
- OTA boot validation performs its flash checks outside the SPI control lock.
  A failed confirmation no longer bypasses the rollback deadline.
- The dashboard keeps Stop and command feedback in view, preserves unsaved
  PI edits and keyboard focus during live updates, and supports vertical
  scrolling through the chart on touchscreens.
- Mobile program rows show the temperature, duration, and delayed-start
  selector. Untimed runs show `No timer`, and the autotune button explains
  when the dryer is busy or needs to cool down.
- Global keep-dry limits save independently of a program's after-drying
  setting. Fan cooldown is configured in the program editor.
- The package contains freshly built, credential-free ESP32-S3 controller
  and SN8Flash adapter images, plus the existing SN8 images.

Verify downloads using the attached `SHA256SUMS`. Back up your controller
configuration before upgrading and use the controller application image for
OTA. Use the factory image for a blank matching ESP32-S3.

The combined plain PI and 30 µs test image completed an eight-hour loaded
PETG run at 60 °C. It peaked at 60.5 °C and held 59.8–60.2 °C with a 60.0 °C
mean over the final two hours. The run logged 1.44 million SPI transfers with
zero new CRC errors, sequence errors, or SN8 frame aborts. The timer turned
off the heater and saved the session. The exact packaged v1.1.0 image still
needs a hardware smoke test.

## v1.0.0 — hardware-validated release

This is the first complete public package of the ESP32-S3 controller, SN8
executor, SN8Flash adapter, Klipper/Moonraker integration, Prometheus endpoint,
and Grafana dashboard.

### Verified firmware assets

| Asset | SHA-256 |
|---|---|
| `esp32-s3-controller-factory.bin` | `5e06ec7b642a4da5db58c575cad8178cb2ed2aa3b33e1d675f00131671562ffa` |
| `esp32-s3-controller.bin` | `17ecc23ae273fc052423c5a07b875d377c8efbd395bc5a15947a89fb3c5ac5ee` |
| `sn8f5703a-executor.bin` | `646d521bacc764164872b8524665230205433ea43f7c3d8528dd26793718d662` |
| `sn8f5703a-safe.bin` | `fb3af6ab7bd87807bea56dd672e6160311e0364dcb0b30aa721fcc46fb06df1b` |
| `sn8flash-esp32-s3-adapter-factory.bin` | `37d5b9d0b3efd11b9af3611880a86ad8a619eefcffbdcb7bb8fc6318c1a250ff` |
| `sn8flash-esp32-s3-adapter.bin` | `5733c7a52f49891623a859c619fb522de9c499f8faae5c2672b3173dc44c166e` |

The SN8 executor and adapter each passed a complete 8,192-byte target readback
using standard `sn8flash` reset behavior. The public S3 binaries are clean
builds of the hardware-validated source with no initial OTA credential embedded;
the user chooses one during first provisioning.

### Hardware acceptance

- Loaded nine-hour PETG timer run at 65 C completed normally.
- Retained final two hours: 64.8-65.2 C, 65.004 C mean, duty 212-221/255.
- Zero safety faults, protocol faults, CRC errors, or sequence errors.
- SN8 cold start and steady 50 Hz traffic passed with zero frame aborts.
- Stalled SSE clients and large history/CSV responses did not interrupt SPI.
- OTA health validation, rollback, configuration/history persistence, fan
  cooldown, touch controls, LCD, ring animations, and short chirp passed.
- Moonraker agent v0.6.1 registered and all 21 public macros loaded.

### Known limitations

- Designed and validated for board revision `SL-YF-2021004-V3.1`; other board
  revisions require independent tracing and validation.
- MQTT is for trusted LANs and does not implement TLS.
- Smart Dry thresholds and learned duty depend on filament, loading, vents,
  room conditions, and sensor calibration.
- Temperature and RH calibration defaults are neutral until compared with
  trusted instruments.
- Wi-Fi automatic reconnection is implemented but an intentional live AP
  restart remains an optional physical test.
- The project does not include SUNLU stock firmware or vendor datasheets.

### Upgrade notes

- Preserve `esp32_controller/include/local_secrets.h`; it is intentionally not
  included or tracked.
- Back up controller configuration from the Web UI before upgrading.
- The Klipper installer preserves the agent configuration and user hook file.
- Never write the SN8 hidden boot bank.
