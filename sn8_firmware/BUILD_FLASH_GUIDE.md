# Build, adjust, flash, and verify

This is the repeatable DIY workflow for the SUNLU S2 SN8F5703A standalone
controller and ESP32-S3 executor profiles.

## Change the buzzer pitch

The carrier divider is near the top of `src/main.c`:

```c
#define BUZZER_CARRIER_DIVIDER 4u
```

The approximate audible carrier is:

```text
pitch_hz = 10416.7 / BUZZER_CARRIER_DIVIDER
```

| Divider | Approximate pitch | Comment |
|---:|---:|---|
| 1 | 10.4 kHz | Exact recovered stock toggle rate; too high on this unit |
| 2 | 5.21 kHz | High |
| 3 | 3.47 kHz | Medium-high |
| 4 | 2.60 kHz | Current user-approved value |
| 5 | 2.08 kHz | Lower |
| 6 | 1.74 kHz | Lower still |
| 8 | 1.30 kHz | Very low |

The sound envelope is controlled separately:

- `BUZZER_NORMAL_ON_TICKS 7u`: about 14 ms for a normal confirmation chirp;
- `BUZZER_FAULT_ON_TICKS 35u`: about 71 ms per fault burst;
- `BUZZER_GAP_TICKS 5u`: quiet gap between repeated bursts;
- `BUZZER_NORMAL_PULSES 1u`: one normal touch/action burst;
- `BUZZER_FAULT_PULSES 6u`: repeated fault warning.

Change only one parameter at a time. The build verifier accepts carrier
dividers from 1 through 32.

In executor mode, the normal chirp starts when the process image carrying its
event is accepted. Seven Timer0 ticks keep the carrier inside the roughly 17 ms
gap before the next 50 Hz SPI frame. Do not lengthen it without rechecking that
timing; the software SPI ISR blocks the Timer2 carrier while a frame is active.

## Build all profiles

```sh
cd sn8_firmware
pio run
python3 scripts/verify_build.py
shasum -a 256 \
  .pio/build/sn8f5703a_safe/firmware.bin \
  .pio/build/sn8f5703a_full/firmware.bin \
  .pio/build/sn8f5703a_executor/firmware.bin
```

Use the safe profile after any change that could affect startup, GPIO, sensor,
timer, watchdog, or heater behavior. Use the full standalone-controller or S3
executor profile only after the safe image passes the relevant device checks.

## Prepare the appliance and adapter

1. Turn normal 24 V dryer power off.
2. Connect only the 3.3 V ESP32-S3 SN8Flash adapter: VDD, GND, and SWAT.
3. For the installed S3 link, depower/disconnect the S3 if its permanent common
   ground bypasses the adapter's switched-ground reset circuit. GPIO10/11/12/13 are
   automatically high-impedance during S3 OTA, but an SN8 reset does not itself
   command the S3 to stop SPI. The S3's dedicated 24-to-5 V step-down must remain
   unpowered during SN8Flash operations.
4. Locate the current serial port instead of assuming an old name:

```sh
ls /dev/cu.usbmodem*
```

For the adapter used during revision-5 validation:

```sh
SN8_PORT=/dev/cu.usbmodemSN8FLASH011
sn8flash --port "$SN8_PORT" -v chip-id
```

The expected result is chip ID `0x633D`, SN8F5703A series, 8,192 bytes of main
flash, and 32-byte pages.

## Flash a selected profile

Safe profile:

```sh
sn8flash --port "$SN8_PORT" -v \
  write --file .pio/build/sn8f5703a_safe/firmware.bin
```

Full profile:

```sh
sn8flash --port "$SN8_PORT" -v \
  write --file .pio/build/sn8f5703a_full/firmware.bin
```

ESP32-S3 executor profile:

```sh
sn8flash --port "$SN8_PORT" -v \
  write --file .pio/build/sn8f5703a_executor/firmware.bin
```

Read the programmed main bank into a new, uniquely named file. Do not overwrite
an earlier validation artifact:

```sh
sn8flash --port "$SN8_PORT" -v \
  read --size 8192 --file manual_readback_YYYY-MM-DD.bin
```

Compare it against the profile just written:

```sh
cmp .pio/build/sn8f5703a_full/firmware.bin \
  manual_readback_YYYY-MM-DD.bin

shasum -a 256 \
  .pio/build/sn8f5703a_full/firmware.bin \
  manual_readback_YYYY-MM-DD.bin

sn8flash --port "$SN8_PORT" -v chip-id
```

`cmp` must print nothing, both hashes must be identical, and the final chip-ID
request must succeed. Substitute the exact safe, full, or executor build path
that was written. The executor is heater-capable: perform its first command
tests with normal 24 V absent, then follow the supervised powered gate in
`VALIDATION.md`.

## Restore your original firmware backup

SUNLU stock firmware is not distributed with this repository. Before the first
write, read the complete main bank into a uniquely named file and record its
hash. To restore that personally captured backup, verify the recorded hash,
write it, and read it back independently:

```sh
shasum -a 256 stock-main-backup.bin

sn8flash --port "$SN8_PORT" -v \
  write --file stock-main-backup.bin

sn8flash --port "$SN8_PORT" -v \
  read --size 8192 --file stock_restore_manual_YYYY-MM-DD.bin

cmp stock-main-backup.bin \
  stock_restore_manual_YYYY-MM-DD.bin

shasum -a 256 \
  stock-main-backup.bin \
  stock_restore_manual_YYYY-MM-DD.bin
```

Never add `--rom-bank boot` or `--dangerous-allow-write-non-main-bank`. The
verified backups make the main firmware recoverable; the hidden boot bank is
unnecessary for ordinary custom-firmware or stock-restore work.
