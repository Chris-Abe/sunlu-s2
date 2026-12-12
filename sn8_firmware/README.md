# SUNLU FilaDryer S2 replacement firmware

This PlatformIO/SDCC project contains both the user-accepted functional 1:1
controller rebuild and the currently installed fail-safe I/O-executor firmware
for the stock SN8F5703A on board `SL-YF-2021004-V3.1`. It is based on the
verified 8 KiB stock dump, complete static analysis, logic captures, continuity
tracing, powered driver measurements, and iterative tests on the real dryer.

Revision 5 was hardware-validated and its independent 8,192-byte readback
matches the generated full image byte-for-byte:

`ab31a1c9068eff635c1c0cc75fccbeec8b7c8eab830146750aa3758871bcb2d2`

This is a functional clone, not a source- or binary-identical recreation. Two
intentional user-approved differences remain: SET starts at PV/units instead of
the stock code's SV field, and the buzzer uses a lower, more pleasant carrier
than the exact stock divider.

## Implemented controller behavior

- TM1729 initialization and the complete 26-byte LCD frame;
- Celsius/Fahrenheit, target, duration, material, and LED-ring menus;
- PLA, PETG, TPU, ABS, PA, and PC presets;
- four active-low touch inputs with release events and debounce;
- stock-observed double-tap Start/Stop with an 800 ms tap window;
- standby with the backlight and ring off and only Start/Stop visible;
- settings editing only while a run is active, starting at PV/units;
- 12-second selection/save timeout and 45-second backlight timeout;
- wake-on-touch without accidentally applying the waking action;
- ADC5 temperature and ADC0 humidity conversion using recovered stock tables;
- smoothed temperature display while the control loop retains live samples;
- hour/minute/second countdown, paused while duration is being edited;
- `CLOSE` no-countdown mode and complete shutdown when the timer reaches zero;
- one fan through Q3, LCD backlight through Q4, P0.0 buzzer, and the U7/U10
  active-low LED ring;
- slower run animation and a fully static ring at target temperature;
- a single short normal buzzer burst and a repeating fault indication;
- watchdog service, boot-off output ordering, settings persistence, and faults;
- guarded heater control with fan/run/state/sensor/heartbeat interlocks, 80 C
  absolute cutoff, 10 C overshoot cutoff, and a 180-second heat-rise test.

## Build profiles

| Profile | Heater output | Settings writes | Intended use |
|---|---|---|---|
| `sn8f5703a_safe` | Compiled out | Compiled out | UI/sensor testing after risky changes |
| `sn8f5703a_full` | Guarded active-low control | Page `0x1FC0` only | Normal complete controller |
| `sn8f5703a_executor` | Guarded ESP-commanded duty | Compiled out | ESP32-S3 main-brain architecture |

Current images (standalone profiles retain UART v1; the executor uses SPI v3):

| Profile | Flash used | 8 KiB BIN SHA-256 |
|---|---:|---|
| safe | 6,207 / 8,128 bytes | `fb3af6ab7bd87807bea56dd672e6160311e0364dcb0b30aa721fcc46fb06df1b` |
| full | 6,328 / 8,128 bytes | `87c2354cb38143e054f96c41ceaf98c48c642e1411661f7234fdf2725bc6d2f9` |
| executor | 6,257 / 8,128 bytes | `646d521bacc764164872b8524665230205433ea43f7c3d8528dd26793718d662` |

The post-build step creates an exactly 8,192-byte `firmware.bin` for each
profile. It verifies and merges the bundled 64-byte `preserved_tail.bin` at
`0x1FC0..0x1FFF`, containing default settings and required option bytes. It
never accesses the hidden 512-byte boot-parameter bank.

## Build and verification

```sh
~/.platformio/penv/bin/pio run
python3 scripts/verify_build.py
```

The verifier checks the final listings and linker maps. Among other invariants,
the safe profile must contain no heater-on instruction and no ISP program
command; the full and executor profiles must each have exactly one gated
heater-on path. The executor cannot write flash, and only a fully valid v3
process image can renew its 1.5-second heater heartbeat. The verifier also checks
startup ordering, stack/buffer separation, recovered lookup tables,
display/time mapping, buzzer configuration, standalone software-UART behavior,
SPI INT1 framing/CRC/bounded waits, and the preserved stock tail.

The complete build, pitch-adjustment, flash, readback, comparison, and stock
restore workflow is in [BUILD_FLASH_GUIDE.md](BUILD_FLASH_GUIDE.md). The dated
hardware execution record is in [VALIDATION.md](VALIDATION.md).

## Confirmed hardware assumptions

- Pin 19/P2.4 drives Q2 and the K20V10A-marked heater MOSFET stage. MCU high is
  off; MCU low is on.
- The large MOSFET gate measured about 0 V idle and about 12 V while heating.
- Pin 20/P2.3 drives the board's single fan through Q3. High is on.
- Pin 21/P2.2 drives the LCD backlight through Q4. High is on.
- Both fan and backlight have permanent load supply and switch the ground side.
- The primary NTC is ADC5/pin 18; it measured 90 kOhm at 28 C with 200 Ohm in
  series to the MCU input.
- The chained 74HC595 LED outputs are active-low: zero illuminates an LED.

## Safety boundary

Revision 5 was tested on the real appliance, including heater operation, and
accepted by the user. That does not automatically validate arbitrary later
source changes. After changes to output initialization, sensor handling,
timers, watchdog logic, or heater control, start again with the safe profile
and the staged checks in `VALIDATION.md`.

Use only the 3.3 V programming adapter while flashing; normal 24 V appliance
power should be off. SN8Flash operations remain manual so choosing safe versus
full cannot happen accidentally. Never write the boot bank.

## ESP32-S3 executor link

The implemented direct 3.3 V four-wire link is:

- S3 GPIO10 CS -> SN8 physical pin 4/P0.2/INT1;
- S3 GPIO11 CLK -> SN8 physical pin 5/P0.3;
- SN8 physical pin 12/P1.2 MISO -> S3 GPIO12;
- S3 GPIO13 MOSI -> SN8 physical pin 17/P1.7; and
- common ground.

Mechanical clearance prevented series resistors. The S3 supplies mode-0
hardware SPI at the validated 100 kHz. The SN8 INT1 software slave shifts a
fixed-size 32-byte full-duplex process image at 50 Hz. P1.2/MISO is low while
idle, CLK/MOSI pull-ups are disabled, only CS retains a weak pull-up, and every
clock wait is bounded. Protocol v3 uses CRC-8 plus pipelined sequence
acknowledgement; event sequences prevent duplicate beeps/fault clears. See
`../esp32_controller/PROTOCOL.md` for the exact byte map.

The current SPI-v3 executor was installed on 2026-09-05 with the 24 V load supply
absent and the S3 unpowered. SN8Flash internally verified all 256 pages; the
independent 8,192-byte readback
`readbacks/executor_short_chirp_readback_2026-09-05.bin` matches the generated image
byte-for-byte and has the SHA-256 shown above. The final chip-ID request again
returned `0x633D`. Normal confirmations now use a roughly 14 ms envelope that
finishes between process frames; repeated fault bursts remain roughly 71 ms.
The S3 never pauses its 50 Hz SPI schedule for a beep.

The S3 is now the only autonomous controller. The executor retains local
sensor validity, fan, main-loop heartbeat, 1.5-second valid-output heartbeat,
80 C absolute, and target-plus-10 C heater gates. Link loss forces heat off,
standby, ring/backlight off, and a timed fan cooldown. It contains no SN8 flash
program command.
