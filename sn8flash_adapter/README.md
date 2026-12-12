# ESP32-S3 SN8Flash adapter

This firmware turns a compatible ESP32-S3 board into a USB CDC to SN8 SWAT
adapter. It presents itself as `SN8Flash ESP32-S3` and follows `sn8flash`'s
default RTS reset polarity, so `--reset-type` and `--reset-invert` are not
needed.

The SN8F5703A remains soldered to the SUNLU controller board. The tested setup
programs it in-circuit with the dryer's 24 V supply disconnected and the main
controller S3 unpowered.

![Tested ESP32-S3 SN8Flash adapter](../docs/images/03-sn8flash-adapter.jpg)

## Wiring used by this build

The host tool is [SN8Flash by silicagel777](https://github.com/silicagel777/SN8Flash). See the [upstream hardware and circuit diagram](https://github.com/silicagel777/SN8Flash#required-hardware) for the USB-UART design. This project uses a second ESP32-S3 as the bridge. Its [firmware](src/main.cpp) maps USB CDC RTS to GPIO3 and switches the target ground.

```text
Computer running sn8flash
          │ USB
          ▼
Programmer ESP32-S3                         SUNLU S2 PCB
  3V3 ───────────────────────────────────── VDD  (SN8 pin 24)
  GPIO2 TX ── series resistor ──┐
  GPIO1 RX ────────────────────┴─────────── SWAT (SN8 pin 22)

  GPIO3 ── 100 Ω ── gate   IRLZ34N
  GND ───────────── source       drain ──── VSS  (SN8 pin 1)
```

The reference build uses soldered PCB test pads. The numbers above identify the SN8 signals for continuity checks, not numbered pads. Keep the switched target ground isolated from any other ground path during programming.

| ESP32-S3 | Connection |
|---|---|
| GPIO2 / UART TX | Through a series resistor to SN8 SWAT |
| GPIO1 / UART RX | SN8 SWAT |
| GPIO3 | Through 100 ohm to IRLZ34N gate |
| 3.3 V | Target VDD |
| GND | IRLZ34N source / programmer ground |
| IRLZ34N drain | Target ground |

GPIO2 and GPIO1 share the half-duplex SWAT node. RTS high turns the MOSFET off
and disconnects target ground for reset; RTS low reconnects target ground.
Confirm pin availability and 3.3 V signaling before adapting this firmware to a
different ESP32-S3 board.

| Adapter | SUNLU SN8F5703A |
|---|---|
| 3.3 V | Pin 24 / VDD |
| Switched target ground | Pin 1 / VSS |
| Shared GPIO2-TX/GPIO1-RX node | Pin 22 / P2.1 / SWAT |

![SN8F5703A pin map](../docs/images/02-sn8f5703a-pinout.png)

The programmer uses VDD, switched ground, and SWAT only. Do not connect the
ESP32 controller's four-wire SPI link to this adapter.

## Build and flash

From the repository root:

```sh
pio run -d sn8flash_adapter
pio run -d sn8flash_adapter -t upload --upload-port SERIAL_PORT
```

Or write `release-assets/sn8flash-esp32-s3-adapter-factory.bin` at offset zero
as documented in the main [installation guide](../INSTALL.md).

After restarting the adapter, find its serial port and test a connected target:

```sh
sn8flash --port SERIAL_PORT -v chip-id
```

The SUNLU S2 board used here reports `0x633D`.

## RX+TX timeout at `chip-id`

`sn8flash` reads back every byte it writes before evaluating the SN8 handshake.
`Failed to read written data ... timed out` means this local echo did not return,
so changing the SN8 restart delay is not the first fix.

Check the bridge in this order:

1. Disconnect normal 24 V power and unpower the main controller S3. Its
   permanent ground can bypass the programmer's switched-ground reset.
2. Restart the flashed adapter and confirm that it enumerates with manufacturer
   `SN8Flash` and product `SN8Flash ESP32-S3`.
3. Confirm GPIO2 TX passes through its series resistor to SWAT and GPIO1 RX is
   tied to that exact same SWAT node. A separate or missing RX wire causes this
   timeout.
4. Check continuity to SN8 pin 22 (SWAT), pin 24 (3.3 V), and pin 1 (ground).
5. Check the IRLZ34N orientation: source to adapter ground, drain to target
   ground, and gate to GPIO3 through 100 ohm.
6. Verify a stable 3.3 V supply at the SN8 and retry:

   ```sh
   sn8flash --port SERIAL_PORT -v chip-id
   ```

No custom restart delay or reset flags were needed with this firmware. The
validated setup returned `0x633D`, completed an 8,192-byte read, and produced a
byte-for-byte executor readback. Once local echo works, a reset or target wiring
problem produces a handshake response error instead; then inspect switched
ground and reset timing.
