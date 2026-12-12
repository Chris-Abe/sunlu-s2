# Hardware validation record

The stock main image, current safe profile, and current full profile are
recoverable. Never write the hidden boot bank.

## SN8 phase-aligned short chirp executor — 2026-09-05

- Normal 24 V and S3 power were disconnected; only the 3.3 V SN8Flash adapter
  supplied power during programming.
- The fresh pre-flash backup
  `readbacks/pre_short_chirp_2026-09-05.bin` matched the installed
  `d767000e09b870955a6d75828190ba777c6a4632539229469e8bbbe8466070ce`
  executor byte-for-byte.
- All three profiles built and passed `scripts/verify_build.py`. The change adds
  nine code bytes and no RAM. Normal one-pulse confirmations use 7 Timer0 ticks
  (about 14 ms); repeated fault bursts retain 35 ticks (about 71 ms). Timer
  configuration, the software-SPI ISR, Timer2 ISR, safety gates, and process
  protocol are unchanged.
- The heater-disabled safe image was written first. SN8Flash internally
  verified all 256 pages; independent readback
  `readbacks/safe_short_chirp_readback_2026-09-05.bin` matched SHA-256
  `fb3af6ab7bd87807bea56dd672e6160311e0364dcb0b30aa721fcc46fb06df1b`.
  The user confirmed its physical chirp sounded clean.
- The final executor then passed the same 256-page internal verification.
  Independent readback
  `readbacks/executor_short_chirp_readback_2026-09-05.bin` is byte-identical to
  the generated 8,192-byte image; both have SHA-256
  `646d521bacc764164872b8524665230205433ea43f7c3d8528dd26793718d662`.
  The final chip-ID request returned `0x633D`.
- After normal power returned, the S3 reported a fresh link, standby, heater
  duty 0, fan off, fault 0, and CRC errors 0. One physical Start/Stop tap
  produced one clean short chirp and one button-count increment without
  starting: maximum SPI gap was 23 ms and no gap over 100 ms was recorded.

## SN8 LCD-ownership executor update — 2026-09-01

- Only the 3.3 V SN8Flash adapter supplied power; normal 24 V and the ESP32-S3
  were disconnected.
- The pre-flash 8,192-byte backup
  `readbacks/pre_lcd_owner_fix_2026-09-01.bin` matched the previously installed
  `cfc781588fbe8afd00c1ddee2f7be0282fcb9b9ae07786ee641192adad081348`
  executor byte-for-byte.
- SN8Flash identified chip `0x633D`, erased and wrote all 256 main-bank pages,
  and completed its internal verification. The hidden boot bank was untouched.
- Independent full readback
  `readbacks/executor_lcd_owner_fix_readback_2026-09-01.bin` matches the generated
  executor byte-for-byte. Both SHA-256 values are
  `d767000e09b870955a6d75828190ba777c6a4632539229469e8bbbe8466070ce`.
- The final post-readback chip-ID request again returned `0x633D`.
- After normal power was restored, read-only live acceptance passed at 26.8 C:
  the SN8 link was fresh, heater/fan were off, and fault/process result were
  both zero. Forty samples retained one stable S3 LCD command despite normal
  raw-ADC movement.
- A short powered PETG warm-up physically confirmed that the rapid adjacent-
  integer LCD PV twitch is gone. The remaining Web/LCD difference is the S3's
  intentional 1.1 C display hysteresis, not competing SN8 display ownership.

## Previous ESP32 main-brain state — 2026-08-31

- Installed SN8 image: `sn8f5703a_executor`, heater output enabled behind
  local fail-safe gates and SN8 flash writes compiled out, SHA-256
  `cfc781588fbe8afd00c1ddee2f7be0282fcb9b9ae07786ee641192adad081348`.
- SN8Flash identified chip `0x633D`, erased and wrote all 256 main-bank pages,
  and completed its internal verification while normal 24 V was disconnected.
- Independent full 8,192-byte readback:
  `readbacks/spi_executor_v3_led_rh_readback_2026-08-30.bin`; `cmp` produced no output and
  both files have the executor SHA-256 above.
- The post-readback chip-ID request again returned `0x633D`.
- The replacement main brain is an ESP32-S3 revision 0.2 with 4 MB embedded
  flash and 2 MB embedded PSRAM, identified live over USB-Serial/JTAG.
- The current SPI-v3 ESP32-S3 build uses 58,856/327,680 bytes RAM and
  845,073/1,966,080 bytes flash. Its 845,440-byte OTA image SHA-256 is
  `c74a782b780ef3b840a742fd28c423645a71865ecb10b1353a33f7c41707b8ea`.
  Both USB and OTA environments built successfully; the USB upload completed
  with esptool's per-region hash verification.
- Fresh-board Wi-Fi provisioning and OTA passed on the test dryer. The current
  OTA returned in standby with heater and fan off, RH `43%` on both processors,
  zero ESP response-CRC/sequence errors, and zero SN8 CRC errors.
- Two compact nominal 24-to-3.3 V converters failed in earlier trials; one
  also damaged the former C3 regulator. Neither converter may be reused.
- Offline cross-firmware verification passed protocol v3, CRC/sequence framing,
  bounded INT1 waits, heartbeat margin,
  local actuator fail-safe, S3 ownership, SSE/auth/API, profiles, scheduling,
  keep-dry, history, diagnostics, and PID-autotune invariants.
- Live read-only acceptance rejected unauthenticated HTTP, accepted Basic and
  token authentication, received a real SSE event, loaded eight profiles and
  history, and reported raw ADC data with a fresh SN8 link.
- A later 15-second stability run held RH at `44%`, temperature at 29.5-29.6 C,
  raw NTC at 3290-3295, and raw RH at 893-898 with no link-error increments.
- Physical running-program observations confirmed `PLA`, `SV 50 C`, and the
  live PV field. A live API change from PLA to PETG simultaneously changed the
  LCD material to `PETG`, changed its LED field to `RUN`, and reset the process
  image to 65 C / 9 h; the user observed both LCD changes. The integer PV still
  changed around its rounding boundary, so the current ESP build widens the
  LCD-only Schmitt window to 0.9 C; its final camera-assisted stability check
  remains pending.
- Stopping that powered test immediately returned heater duty to zero. Timed
  cooldown mode (`1` minute) kept the fan on during cooldown and then returned
  it to off; the live state reported cooldown inactive afterward.
- A subsequent loaded 65 C normal-cycle history proved the old control defect:
  duty remained 255 through 61.7 C, dropped at about 62.0 C to mostly 161-181,
  and temperature plateaued at 61.8-62.2 C for roughly seven minutes. With
  Ki=0.19, the fixed integral clamp allowed at most 19/255 additional duty.
- Settings schema v4 preserves profiles and cooldown settings, migrates the
  stored `54.11 / 0.19 / 60` tune to `54.11 / 0.19 / 0`, and installs a
  feed-forward thermal PI law with full-range integral authority, anti-windup,
  and full boost until 1 C below target.
- Relay autotune now switches full/zero heater power between target and target
  minus 5 C, allows 45 minutes for loaded warm-up, measures four complete
  cycles, has a three-hour overall timeout, and reports phase/elapsed progress.
  It saves PI gains with Kd zero.
- The 65 C tune was explicitly started with the user's real spool and PTFE
  spacer installed. At the documentation snapshot it was healthy in `warming`:
  44.0 C after 234 seconds, heater 255, fan on, no SN8 fault/process error,
  zero SN8 CRC errors, and one accumulated S3 response-CRC/sequence event.
  Completion and post-tune normal-cycle evidence remain pending.
- The explicitly authorized no-load command exercise passed profile save and
  selection, program update, delayed start/cancel, keep-dry and PID persistence,
  Start/Stop, current-session sampling and summary creation, and PID-autotune
  start/abort. The 24 V load supply remained absent throughout.
- Safari visual inspection showed the complete responsive dashboard, live
  metrics, curve, program/profile editors, delayed start, keep-dry, PID/autotune,
  fresh diagnostics, and both generated session-history rows. A completion
  audit then fixed the keep-dry handoff to begin its own correctly based graph
  session; the final OTA and post-reboot live health check both passed.

The earlier UART-v2 C3 run established the ESP-owned state machine,
authenticated live UI/API, persistence, and no-load actuator-command path.
SPI-v3 is installed and independently read back on the SN8; S3 USB/OTA, live
link, LCD profile/LED propagation, RH agreement, powered heater authority, and
timed cooldown have all passed. The active loaded 65 C autotune and a following
normal 65 C settling run are the remaining control gates.

## Final accepted state — 2026-08-29

- MCU: chip ID `0x633D`, SN8F5703A series, 8,192-byte main flash, 32-byte pages.
- Legacy adapter used for this 2026-08-29 record:
  `/dev/cu.usbmodemSN8FLASH011`, then requiring the old
  `--reset-type dtr --reset-invert` options. The current adapter firmware uses
  standard RTS behavior; follow `BUILD_FLASH_GUIDE.md` for present commands.
- Installed image: revision-5 `sn8f5703a_full`.
- Generated/full-image SHA-256:
  `ab31a1c9068eff635c1c0cc75fccbeec8b7c8eab830146750aa3758871bcb2d2`.
- Independent readback:
  `readbacks/full_rev5_readback_2026-08-29.bin`.
- The generated image and readback compare byte-for-byte; both hashes match.
- A final post-readback chip-ID request succeeded.
- Revision 5 was exercised on the real appliance, including heater operation,
  and the user accepted it as the completed functional 1:1 rebuild.

Revision 5 intentionally starts SET at PV/units, rather than the stock decoded
SV-first transition, and retains the lower user-approved buzzer carrier. These
are known preferences, not unresolved defects.

Current build artifacts:

| Profile | Used bytes | SHA-256 |
|---|---:|---|
| safe | 4,939 / 8,128 | `a14964205d668caac0bd8f75795370d2c34f796f8e2a34585ae91d0a2b855452` |
| full | 5,060 / 8,128 | `ab31a1c9068eff635c1c0cc75fccbeec8b7c8eab830146750aa3758871bcb2d2` |

## Iterative execution history

The earlier runs remain useful evidence of how the final behavior was derived:

- Revision 3 safe was written, internally verified, independently read back,
  and passed the heater-disabled UI gate. Its readback is
  `readbacks/safe_ui_rev3_readback_2026-08-29.bin`.
- Revision 3 full was written with the heater foil disconnected and read back
  to `readbacks/full_no_load_readback_2026-08-29.bin`.
- Powered measurements confirmed P2.4 high/gate near 0 V at idle and the large
  MOSFET gate near 12 V during a commanded heating interval.
- Subsequent appliance tests validated the heater path and exposed UI fidelity
  details that became revisions 4 and 5.
- Revision 4 full SHA-256 was
  `ae45d578ba223053947ef1d08433de94d62413c01c90662215ffcab2136a71cd`;
  its independent readback is `readbacks/full_rev4_readback_2026-08-29.bin`.
  The user accepted its timeouts, saved-selection behavior, temperature
  smoothing, target-static ring, and heater control. The remaining observations
  were a double normal beep and SET beginning at SV.
- Stock-code reinspection identified `timed_output_pattern` at `0x0F89` and
  showed that touch pattern 3 is one short carrier burst followed by a quiet
  tail. Revision 5 therefore uses one normal burst and starts SET at PV/units.
- The revision-5 generated image was flashed, independently read back, and
  accepted on the appliance.

Before revision 3, a linker audit found direct RAM approaching the absolute
settings-ISP buffer at `0x60..0x7F`. Presets and PID terms were moved to XRAM,
direct data now ends below that buffer, the stack begins in upper IRAM at
`0x80`, and the verifier rejects future overlap.

## What the completed device test covered

- safe startup with the active-low heater command held off;
- LCD layout, temperature, humidity, all four controls, and touch-on-release;
- double-tap Start/Stop and standby with only the Start/Stop icon visible;
- PV, SV, time, material, LED mode, save timeout, and backlight wake/timeout;
- correct hours/minutes/seconds countdown and pause during duration editing;
- fan, backlight, buzzer, and active-low U7/U10 LED ring;
- slower run animation and static ring when target temperature is reached;
- smoothed temperature display;
- heater switching, stop/fault interlocks, and normal temperature control;
- timer expiry returning all controlled outputs to the off state;
- settings persistence and continued SWAT/SN8Flash access.

## Validation policy for future changes

The current revision is accepted, but any later change to startup, GPIO,
interrupts, sensor conversion, heater control, watchdog handling, or output
interlocks should be treated as a new firmware revision:

1. Rebuild both profiles and run `python3 scripts/verify_build.py`.
2. Flash `sn8f5703a_safe` first with normal 24 V power off.
3. Independently read back all 8,192 bytes and compare both bytes and SHA-256.
4. Test UI, sensors, timeout behavior, reset, and faults with heater activation
   compiled out.
5. Only then build/flash the full profile and repeat the independent readback.
6. Test heater changes with supervision, airflow, an external temperature
   reference, and a physical power disconnect immediately available.

The copy-and-paste commands are in [BUILD_FLASH_GUIDE.md](BUILD_FLASH_GUIDE.md).

## Restore stock

Stock firmware is not distributed here. Restore only the complete main-bank
backup captured from your own dryer before its first write. Verify it against
the hash recorded at capture time, write it using the adapter's standard RTS
reset behavior, and independently read it back. Never use `--rom-bank boot` or
`--dangerous-allow-write-non-main-bank`.
