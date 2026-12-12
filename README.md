<h1 align="center"><img src="docs/images/sunlu-s2-banner.png" width="100%" alt="SUNLU S2 · ESP32-S3 Controller — open-source firmware"></h1>

<p align="center">
  <a href="RELEASE_NOTES.md"><img src="docs/images/badge-firmware.svg" alt="Firmware 1.2.0 candidate"></a>
  <a href="esp32_controller/README.md"><img src="docs/images/badge-chip.svg" alt="ESP32-S3"></a>
  <a href="esp32_controller/platformio.ini"><img src="docs/images/badge-build.svg" alt="Build with PlatformIO"></a>
  <a href="LICENSE"><img src="docs/images/badge-license.svg" alt="MIT license"></a>
</p>

<p align="center"><strong>Run your SUNLU FilaDryer S2 from a local web dashboard and keep the original display, touch buttons and LED ring.</strong></p>

<p align="center">
  <a href="INSTALL.md">Installation</a> ·
  <a href="release-assets/README.md">Firmware</a> ·
  <a href="INSTALL.md#4-wire-the-esp32-s3">Wiring</a> ·
  <a href="#integrations">Integrations</a> ·
  <a href="docs/TROUBLESHOOTING.md">Troubleshooting</a>
</p>

![The S2 dashboard during PETG warm-up. The white temperature curve rises toward 60 °C while the green line tracks heater duty and purple tracks humidity.](docs/images/s2-dashboard.png)

<p align="center"><em>Recorded PETG warm-up on v1.2.0 · <a href="docs/images/s2-compact.png">Open the compact phone view</a></em></p>

> [!IMPORTANT]
> **Tested hardware.** Testing has been limited to one SUNLU FilaDryer S2 with PCB **SL-YF-2021004-V3.1** and a Sonix **SN8F5703A**. Other revisions are unverified. Check both markings before following the wiring or flashing instructions. Installation requires soldering and replaces the original MCU firmware.
>
> **Use of AI.** I used OpenAI Codex extensively to develop the firmware, write tests and prepare the documentation. This project controls a heater. Review the wiring, firmware and safety checks yourself, and supervise testing. See the [hardware validation record](README.md#a-measured-petg-run) for what has actually been tested.

## What you can do

| Task | Dashboard controls |
|---|---|
| **Set a program** | Save eight material profiles with independent temperature, duration, lighting and cooldown settings. |
| **Count time at temperature** | Start the countdown immediately or on reaching the target. For a timed web start, the warm-up allowance is capped at 90 minutes. |
| **Use Smart Dry** | See the minimum runtime, temperature stability and moisture trend. Let a sustained plateau finish the cycle early, then cool down or switch to keep-dry. |
| **Change plans** | Add 15, 30 or 60 minutes to this run. Pause to turn off heat and start fan cooldown. Resume on the same graph. |
| **Review a run** | Zoom into timeline markers, compare two sessions or export CSV. The dryer retains 12 summaries and five traces with adaptive sampling. |
| **Make it yours** | Choose Standard, Compact or Advanced, move sections, change graph colors or design an animation for the 16-segment LED ring. |
| **Investigate an interruption** | Check the last 16 black-box events, inspect pre-event readings and download a diagnostic report. |

Smart Dry measures the **air inside the dryer**. It cannot tell you how much water remains in the filament. Vent position and temperature changes affect those readings.

**After a power cut**, the controller can offer the latest checkpoint. Inspect the dryer and spool before choosing Resume or Discard. Recovery starts a new trace and requires confirmation. Checkpoints normally update about every five active minutes, so the remaining time is approximate.

## How it works

![The browser exchanges data with the ESP32-S3 over HTTP and server-sent events. The S3 exchanges commands and sensor readings with the SN8F5703A over SPI at 50 Hz.](docs/images/architecture.svg)

The original controller has just **8 KiB of main flash**. Reverse-engineering its firmware and 26-byte LCD frame made it possible to keep the factory controls while moving the drying programs and web interface to the ESP32-S3.

The **ESP32-S3** runs the PI temperature controller, timer, history and network services. A supervised autotune can suggest new gains for you to review. The **SN8F5703A** reads the sensors and buttons and drives the heater, fan, display, LEDs and buzzer. It checks each command independently and blocks heating on stale communication, invalid sensor readings or thermal faults.

The two processors exchange CRC-checked frames every 20 ms. The [SPI protocol](esp32_controller/PROTOCOL.md) documents the frame layout and interlocks.

## Before opening the dryer

| Installed controller | Original MCU pin map | Programming adapter |
|:---:|:---:|:---:|
| [![ESP32-S3 and converter fitted to the original board](docs/images/01-controller-installed.jpg)](docs/images/01-controller-installed.jpg) | [![Reconstructed Sonix pin map](docs/images/02-sn8f5703a-pinout.png)](docs/images/02-sn8f5703a-pinout.png) | [![Prototype USB-to-SWAT adapter](docs/images/03-sn8flash-adapter.jpg)](docs/images/03-sn8flash-adapter.jpg) |

You need a matching S2 board, an ESP32-S3 with at least 4 MB of flash, a suitable 24 V to 5 V converter and a 3.3 V SWAT programmer. On the reference dryer, the wires are soldered to **PCB test pads** connected to the SN8. The pin map identifies the corresponding signals. It does not show the physical pad locations.

**Why two ESP32s?** One ESP32-S3 stays inside the dryer. The second runs the [USB-to-SWAT adapter firmware](sn8flash_adapter/README.md) while [silicagel777’s SN8Flash](https://github.com/silicagel777/SN8Flash) runs on the computer. You can skip the second S3 if you already have a compatible programmer. See the [upstream circuit](https://github.com/silicagel777/SN8Flash#required-hardware) and the [ESP32-S3 wiring used here](sn8flash_adapter/README.md#wiring-used-by-this-build).

> [!WARNING]
> Disconnect appliance power before opening the dryer, wiring it or programming the SN8. Never connect 24 V directly to the ESP32-S3. Back up the entire original SN8 main bank before writing anything. Leave the hidden boot bank untouched. The complete stock image and vendor datasheets are excluded. The build retains [64 bytes of stock settings and option data](sn8_firmware/README.md).

### Installation path

1. **[Identify the board and prepare the programmer](INSTALL.md#1-requirements).** Check the hardware against the photos and pin map. Read the full guide before connecting power.
2. **[Back up and verify the SN8](INSTALL.md#3-flash-the-sn8-executor).** The dual-controller build uses the executor image. Verify the flash contents with an independent readback.
3. **[Wire the S3](INSTALL.md#4-wire-the-esp32-s3)** and [install its firmware](INSTALL.md#5-install-the-esp32-s3-controller). Choose the factory image for a matching blank board or the application image for subsequent OTA updates. Check the [SHA-256 sums](release-assets/SHA256SUMS) from the same package.
4. **[Configure the dryer](INSTALL.md#6-configure-the-dryer)** and follow the [first supervised run](INSTALL.md#9-first-supervised-run). Confirm the sensors, fan, heater output and Stop behavior before relying on the controller.

Already running the S3 controller? Save a configuration backup and check the [release notes](RELEASE_NOTES.md) before updating. Allow drying and cooldown to finish first. OTA interrupts control.

## A measured PETG run

![Temperature plot from a loaded eight-hour PETG test. The dryer reached 60 °C after 50 minutes 48 seconds and held near the target for the rest of the run.](docs/images/petg-60c.svg)

The December 7 test used the plain PI controller and a 30 µs SPI chip-select delay on the reference dryer. It reached **60 °C in 50 min 48 s**, peaked at **60.5 °C** and averaged **60.0 °C** over the final two hours. The plot uses one-minute readings. The final range comes from the finer ten-second trace.

| Firmware | Evidence from the reference dryer |
|---|---|
| v1.0.0 | Nine-hour loaded PETG cycle at 65 °C. The final two hours ranged from 64.8 to 65.2 °C. |
| December 7 PI test build | Eight-hour cycle above. No new CRC errors, sequence errors or SN8 frame aborts in 1.44 million transfers. |
| **v1.2.0 candidate** | Build `07e8e28f0153e216` passed OTA boot validation and live API checks in standby. Five traces and 12 summaries survived. The recorded PETG run used an earlier candidate. |

The earlier long runs used different builds. **Physical pause/resume, power-cut recovery and a full v1.2.0 cycle still need validation.** See the [validation procedure](sn8_firmware/VALIDATION.md) and [release notes](RELEASE_NOTES.md).

## Integrations

The local dashboard works on its own. Open `http://sunlu-s2-s3.local/` or the dryer's IP address after provisioning.

| Integration | What it adds |
|---|---|
| [Home Assistant and MQTT](INSTALL.md#6-configure-the-dryer) | Device discovery, retained state, availability and controls. |
| [Klipper and Mainsail](klipper_addon/README.md) | A Moonraker agent and 21 macros for the printer console. |
| [Prometheus and Grafana](PROMETHEUS.md) | A local metrics endpoint and a [12-panel dashboard](grafana.json). |
| [REST and live events](esp32_controller/README.md#local-web-ui-and-api) | Status, profiles, history, commands and server-sent events for your own tools. |

Use a trusted local network. HTTP and MQTT are unencrypted. An optional command key protects HTTP commands except Stop. Read endpoints remain open. Keep the dryer off the public Internet and review the [security policy](SECURITY.md).

## Build and contribute

<details>
<summary><strong>Build and check the firmware locally</strong></summary>

Run these from the repository root with the [build prerequisites](INSTALL.md#software) installed. These commands compile and test locally without uploading to hardware.

```sh
python3 -m pip install --user platformio
pio run -d sn8_firmware
python3 sn8_firmware/scripts/verify_build.py
pio run -d esp32_controller -e usb
python3 esp32_controller/scripts/verify_firmware.py
python3 esp32_controller/scripts/verify_monitoring.py
python3 esp32_controller/scripts/test_session_persistence.py
pio run -d sn8flash_adapter
(cd klipper_addon && python3 -m unittest discover -s tests -v)
python3 release-assets/verify.py
```

The [CI workflow](.github/workflows/ci.yml) also runs the C++ tests under sanitizers. The [SN8 build guide](sn8_firmware/BUILD_FLASH_GUIDE.md) explains the firmware variants.

</details>

For a reproducible issue, include the board marking, firmware version, build ID and a reviewed diagnostic export. Start with [troubleshooting](docs/TROUBLESHOOTING.md) and [contributing](CONTRIBUTING.md). Report security or heater-control concerns privately through the channels in [SECURITY.md](SECURITY.md).

Project-authored code and documentation are available under the [MIT License](LICENSE). See [third-party notices](THIRD_PARTY.md) for dependencies and retained device data. This is an independent project with no affiliation with or endorsement from SUNLU. Product names and trademarks belong to their respective owners.
