# Contributing

Contributions are welcome when they preserve the safety boundaries and include
proportionate validation.

## Development checks

```sh
pio run -d sn8_firmware
python3 sn8_firmware/scripts/verify_build.py

pio run -d esp32_controller -e usb
python3 esp32_controller/scripts/verify_firmware.py
python3 esp32_controller/scripts/verify_monitoring.py

pio run -d sn8flash_adapter
(cd klipper_addon && python3 -m unittest discover -s tests -v)
```

Keep credentials, device configuration exports, stock firmware, readbacks,
logic captures, and private network details out of commits.

Changes to heater output, sensors, timers, watchdogs, SPI framing, or startup
ordering require the safe SN8 profile and the staged process in
`sn8_firmware/VALIDATION.md`. Describe real-hardware evidence separately
from simulations and source checks.

Keep pull requests focused. Explain the concrete failure or user-visible
behavior, the resulting change, validation performed, and any remaining risk.
