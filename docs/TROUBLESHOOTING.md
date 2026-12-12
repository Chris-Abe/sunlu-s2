# Troubleshooting

## `sn8flash` cannot read back RX+TX data

This error is a failed local echo between the bridge's TX and RX paths, before
the SN8 handshake. Follow the illustrated
[`sn8flash_adapter` checks](../sn8flash_adapter/README.md#rxtx-timeout-at-chip-id),
especially the shared GPIO2-TX/GPIO1-RX SWAT node. A restart-delay adjustment
does not repair this error.

Keep normal appliance power disconnected whenever the SN8 link, sensor values,
or executed heater output are uncertain.

## The ESP32 does not create the setup network

- Confirm the factory or USB upload completed without an error.
- Restart the ESP32 once after flashing.
- Look for `SUNLU-S2-S3-Setup-XXXXXX` from a nearby device.
- If the controller already has Wi-Fi settings, check DHCP or try
  `http://sunlu-s2-s3.local/` instead.

## The Web UI loads but the SN8 is offline

- Confirm all four SPI wires and common 3.3 V logic ground against the table in
  `INSTALL.md`.
- Confirm CLK and MOSI are not swapped.
- Ensure the SN8Flash adapter is fully removed and its switched-ground wiring
  is no longer in circuit.
- Keep heater power disconnected until link age returns near zero, fault is
  zero, and CRC/sequence counters remain stable.

## SN8 frame-abort or CRC counters increase

A single non-growing value can be historical. Record the counter values and
check whether they continue to rise. The validated firmware preloads SPI idle
levels before enabling pins and keeps 50 Hz control separate from Web/network
work. Growing counters indicate wiring, signal-integrity, reset, or scheduling
trouble and should be investigated before heating.

## `sn8flash` cannot connect

- Confirm the adapter appears as a serial device and no monitor has the port
  open.
- Use `sn8flash --port SERIAL_PORT -v chip-id` without reset-selection options
  for the included adapter firmware.
- Confirm normal 24 V dryer power and the controller S3 are disconnected.
- Verify 3.3 V, SWAT, and the switched target-ground MOSFET wiring.

## OTA authentication works but upload never starts

On a host with Wi-Fi and Ethernet active at once, the invitation may leave on
the wrong interface. Set the local source address that reaches the dryer:

```sh
export SUNLU_OTA_HOST_IP=192.168.1.20
pio run -d esp32_controller -e ota -t upload
```

Leave `SUNLU_OTA_HOST_IP` unset on a normal single-interface host.

If a controller upgraded from older firmware has Wi-Fi configured and no OTA
password, OTA stays disabled. Use the USB source-build procedure in
[the installation guide](../INSTALL.md#5-install-the-esp32-s3-controller) with
a private `local_secrets.h` to initialize the password.

## A new OTA image rolls back

Rollback means the new image did not sustain Wi-Fi, Web server, and SN8-link
health during its confirmation window. Reopen the previous working image,
inspect Diagnostics and `/api/black-box`, then fix the cause before retrying.
Do not repeatedly force an unhealthy image valid.

## Klipper macros do not appear

- Check `systemctl status moonraker-sunlu-s2` and its journal.
- Confirm `sunlu_s2_macros.cfg` and `sunlu_s2_hooks.cfg` are included by
  `printer.cfg`.
- Run Klipper `RESTART` after reviewing the files.
- Use `DRYER_STATUS` to test the agent without starting a run.

## Grafana has no data

- Open `http://DRYER_IP/metrics` directly.
- Check the Prometheus target is `UP` and uses a 10-second scrape interval.
- Import `grafana.json` and select the correct Prometheus datasource.

## Useful diagnostics

- `/api/status`: live controller, output, SPI, network, and firmware state.
- `/api/black-box`: newest persistent anomaly records with pre-event context.
- `/api/safety/events`: persistent thermal/safety warnings.
- `/metrics`: Prometheus values and counters.
- Web UI configuration backup: settings without API token or MQTT password.
