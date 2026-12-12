# Installation guide

This guide installs the recommended ESP32-S3 plus SN8-executor architecture.
Read the whole procedure before powering or flashing the dryer.

> [!IMPORTANT]
> **Tested hardware.** Testing has been limited to one SUNLU FilaDryer S2 with PCB **SL-YF-2021004-V3.1** and a Sonix **SN8F5703A**. Other revisions are unverified. Check both markings before following the wiring or flashing instructions. Installation requires soldering and replaces the original MCU firmware.
>
> **Use of AI.** I used OpenAI Codex extensively to develop the firmware, write tests and prepare the documentation. This project controls a heater. Review the wiring, firmware and safety checks yourself, and supervise testing. See the [hardware validation record](README.md#a-measured-petg-run) for what has actually been tested.

## 1. Requirements

### Hardware

- SUNLU FilaDryer S2 controller board `SL-YF-2021004-V3.1` with SN8F5703A.
- ESP32-S3 development board with at least 4 MB flash.
- Properly rated and tested 24-to-5 V converter for the S3 5 V/VBUS input.
- 3.3 V SN8 SWAT programmer. The included ESP32-S3 adapter firmware is one
  proven option.
- Common 3.3 V logic ground and four S3/SN8 signal wires.

### Software

- Python 3.9 or newer.
- [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/).
- [Espressif esptool](https://docs.espressif.com/projects/esptool/).
- [`sn8flash` 1.0.7 or newer](https://crates.io/crates/sn8flash).
- Git.

```sh
python3 -m pip install --user platformio esptool
cargo install sn8flash
```

All commands below start in the repository root unless a step explicitly says
otherwise. Replace macOS `/dev/cu.usbmodem...` examples with the actual serial
device, such as `/dev/ttyUSB0` on Linux.

## 2. Build the SN8Flash adapter

This step uses a **second ESP32-S3** as a temporary programmer. The permanent dryer controller is installed in steps 4 and 5. Skip step 2 if you already have a compatible 3.3 V SWAT adapter.

[SN8Flash by silicagel777](https://github.com/silicagel777/SN8Flash) runs on the computer. Its [hardware section](https://github.com/silicagel777/SN8Flash#required-hardware) shows the USB-UART reference circuit. For the second ESP32-S3, use the [adapter wiring diagram](sn8flash_adapter/README.md#wiring-used-by-this-build) and firmware below.

```sh
pio run -d sn8flash_adapter
pio run -d sn8flash_adapter -t upload \
  --upload-port /dev/cu.usbmodemYOUR_ESP32
```

Restart the adapter after flashing. It should enumerate as `SN8Flash ESP32-S3`.
The firmware maps the host's standard RTS reset behavior to the adapter's
switched target-ground circuit, so no reset inversion options are required.
See the illustrated [`sn8flash_adapter` guide](sn8flash_adapter/README.md) for
the exact in-circuit wiring and RX/TX timeout diagnosis.

Alternatively, flash the bundled factory image to a matching ESP32-S3 board:

```sh
python3 -m esptool --chip esp32s3 --port /dev/cu.usbmodemYOUR_ESP32 \
  write_flash 0x0 release-assets/sn8flash-esp32-s3-adapter-factory.bin
```

## 3. Flash the SN8 executor

1. Disconnect the dryer's normal 24 V supply.
2. Disconnect/depower the controller S3 so its permanent ground cannot bypass
   the programmer's switched-ground reset.
3. Connect only the programmer's 3.3 V, switched target ground, and SWAT signals. The reference build uses the PCB test pads. With power removed, verify continuity to the [identified SN8 pins](sn8flash_adapter/README.md#wiring-used-by-this-build) before soldering.
4. Find the current serial port:

```sh
ls /dev/cu.usbmodem*
export SN8_PORT=/dev/cu.usbmodemSN8FLASH011
sn8flash --port "$SN8_PORT" -v chip-id
```

The expected chip ID is `0x633D`, with 8,192 bytes of main flash and 32-byte
pages.

Before writing anything, save your own stock main-bank recovery image. Keep it
outside the repository and record its hash:

```sh
sn8flash --port "$SN8_PORT" -v \
  read --size 8192 --file stock-main-backup.bin
shasum -a 256 stock-main-backup.bin
```

Build the SN8 source:

```sh
pio run -d sn8_firmware
python3 sn8_firmware/scripts/verify_build.py
```

The build produces three profiles. `sn8f5703a_executor` is the required image
for the S3 architecture. `sn8f5703a_safe` compiles out heater activation and is
intended for staged testing. `sn8f5703a_full` is a standalone controller and
must not be mixed with the S3 architecture.

Write and independently read back the executor main bank:

```sh
sn8flash --port "$SN8_PORT" -v \
  write --file sn8_firmware/.pio/build/sn8f5703a_executor/firmware.bin

sn8flash --port "$SN8_PORT" -v \
  read --size 8192 --file executor-readback.bin

cmp sn8_firmware/.pio/build/sn8f5703a_executor/firmware.bin executor-readback.bin
shasum -a 256 sn8_firmware/.pio/build/sn8f5703a_executor/firmware.bin executor-readback.bin
sn8flash --port "$SN8_PORT" -v chip-id
```

`cmp` must produce no output and both hashes must match. Never pass
`--rom-bank boot` or `--dangerous-allow-write-non-main-bank`.

The full build, safe-first workflow, and recovery details are in
[`sn8_firmware/BUILD_FLASH_GUIDE.md`](sn8_firmware/BUILD_FLASH_GUIDE.md).

## 4. Wire the ESP32-S3

Remove the programmer before connecting the permanent controller. The table identifies electrical endpoints by SN8 pin number. The reference installation uses solder connections at the PCB test pads. Verify each pad against the pin map with the board unpowered.

| Signal | Connection |
|---|---|
| CS | S3 GPIO10 -> SN8 pin 4 / P0.2 / INT1 |
| CLK | S3 GPIO11 -> SN8 pin 5 / P0.3 |
| MISO | SN8 pin 12 / P1.2 -> S3 GPIO12 |
| MOSI | S3 GPIO13 -> SN8 pin 17 / P1.7 |
| Logic reference | Common 3.3 V ground |

Power the S3 from a tested 24-to-5 V converter into 5 V/VBUS. Do not feed the
dryer supply into a 3.3 V pin. See
[`esp32_controller/PROTOCOL.md`](esp32_controller/PROTOCOL.md) for framing,
electrical behavior during reset, and all fail-safe gates.

## 5. Install the ESP32-S3 controller

Create the private build header:

```sh
cp esp32_controller/include/local_secrets.example.h \
  esp32_controller/include/local_secrets.h
```

Edit `esp32_controller/include/local_secrets.h` and choose a private OTA password. The file is
ignored by Git and must never be committed.

Build and perform the initial USB upload:

```sh
pio run -d esp32_controller -e usb
python3 esp32_controller/scripts/verify_firmware.py
python3 esp32_controller/scripts/verify_monitoring.py
pio run -d esp32_controller -e usb -t upload \
  --upload-port /dev/cu.usbmodemYOUR_ESP32
```

For a matching blank ESP32-S3, the bundled credential-free factory image can
be written directly instead:

```sh
python3 -m esptool --chip esp32s3 --port /dev/cu.usbmodemYOUR_ESP32 \
  write_flash 0x0 release-assets/esp32-s3-controller-factory.bin
```

When no Wi-Fi configuration exists, the S3 creates an access point named
`SUNLU-S2-S3-Setup-XXXXXX`. Join it, open `http://192.168.4.1/`, enter the Wi-Fi
and OTA settings, and let the controller restart. A new setup requires a
non-empty OTA password. Leave that field blank to keep an existing password.

The separate optional command key accepts 16–64 ASCII letters, digits,
underscores and hyphens. Choose a unique random key when provisioning in
a trusted location. Blank keeps the existing key or leaves command access
open on a new installation. Enter it under Dryer settings in each dashboard
tab. Configure any HTTP clients before relying on remote control. See
[Security](SECURITY.md) for what the key covers.
Find the controller's DHCP address or use
`http://sunlu-s2-s3.local/` where mDNS is available.

Before restoring normal heater power, confirm in the Web UI:

- mode is `standby`;
- SN8 link age is near zero and fault is zero;
- SN8 and S3 CRC/sequence counters do not increase;
- commanded and executed heater duty are zero;
- fan is off unless a configured cooldown is active.

For later OTA updates, set `upload_port` in `esp32_controller/platformio.ini` to
the dryer's address, keep the matching password in `local_secrets.h`, and run:

```sh
pio run -d esp32_controller -e ota -t upload
```

On a computer with multiple active network interfaces, set
`SUNLU_OTA_HOST_IP` to the local address of the interface that reaches the
dryer before running the upload. Leave it unset on a normal single-interface
host.

New images remain rollback-pending until Wi-Fi, Web, and SN8 health pass the
validation window. Wait for Diagnostics to report OTA state `valid`.
Before an upgrade or power cycle, check that `session_storage.pending` is zero
and `completion_pending` is false in `/api/status`.

## 6. Configure the dryer

Open the local Web UI. Configure programs, PI values, cooldown, Smart Dry,
calibration, LED patterns, MQTT, and custom animations there. Configuration
backup omits the API token and MQTT password.

MQTT is optional. Enter the broker host, port, credentials, base topic, and
Home Assistant discovery prefix under Settings. Enabling discovery creates the
dryer device and its entities automatically. Keep MQTT on a trusted network;
this release does not implement TLS.

## 7. Install Klipper and Moonraker integration

Copy `klipper_addon` to the Klipper host, then run there:

```sh
cd klipper_addon
chmod +x install.sh uninstall.sh
./install.sh --dryer-url http://DRYER_IP
```

The installer adds the dependency-free agent service, configuration, 21
`DRYER_*` macros, optional event hooks, backups, and a Mainsail sidebar link. It
does not restart Klipper. Review the installed files, then run `RESTART` in
Mainsail during a safe printer window. Confirm with:

```text
DRYER_STATUS
DRYER_EVENTS
```

See [`klipper_addon/README.md`](klipper_addon/README.md) for all macros,
extension calls, hooks, upgrades, diagnostics, and uninstall behavior.

## 8. Install Prometheus and Grafana monitoring

Add the dryer to Prometheus, substituting its address:

```yaml
scrape_configs:
  - job_name: sunlu_s2
    scrape_interval: 10s
    scrape_timeout: 3s
    static_configs:
      - targets: [DRYER_IP:80]
```

Reload Prometheus, import [`grafana.json`](grafana.json) in Grafana, and select
the Prometheus datasource when prompted. The dashboard covers temperature,
humidity, outputs, SPI timing, Wi-Fi, memory, safety, and black-box events.
[`PROMETHEUS.md`](PROMETHEUS.md) documents the endpoints.

## 9. First supervised run

Keep the dryer attended for the first heated run. Start with a conservative
target, confirm the fan starts before heater duty rises, compare Web and LCD
readings, and watch executed output telemetry. Stop immediately if the sensor,
fan, enclosure, smell, or temperature behavior is unexpected.

Do not accept automatically generated autotune gains without completing the
separate supervised identification and proposal review.

If a step does not behave as described, keep heater power disconnected and use
the [troubleshooting guide](docs/TROUBLESHOOTING.md).
