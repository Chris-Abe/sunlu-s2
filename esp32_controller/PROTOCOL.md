# SN8 executor process-image protocol v3

The ESP32-S3 is the controller. The SN8F5703A is a raw-I/O executor that
samples sensors/buttons, renders the LCD and LED ring, drives fan/backlight/
buzzer, and applies the S3's heater duty only while every local safety gate is
true.

## Physical link

| Signal | Direction | Connection |
|---|---|---|
| CS | S3 -> SN8 | GPIO10 -> physical pin 4/P0.2/INT1 |
| CLK | S3 -> SN8 | GPIO11 -> physical pin 5/P0.3 |
| MISO | SN8 -> S3 | physical pin 12/P1.2 -> GPIO12 |
| MOSI | S3 -> SN8 | GPIO13 -> physical pin 17/P1.7 |
| Reference | shared | common 3.3 V logic ground |

The S3 uses hardware SPI master mode 0, MSB first, at 100 kHz. The
SN8 uses a falling-edge INT1 software slave. The S3 asserts CS for 30 µs
before the first clock edge. Each 32-byte transfer takes about 2.56 ms on the
wire, and transactions start every 20 ms (50 Hz). This configuration passed
1.44 million transfers with zero new SPI errors during an eight-hour loaded
PETG run. Earlier 250 kHz trials with byte gaps failed full-frame validation.

Mechanical clearance prevented series resistors. During reset/OTA all four S3
pins become inputs. The executor holds MISO low while idle, disables the CLK
and MOSI pull-ups, and retains only a weak CS pull-up so an unpowered S3 cannot
leave CS asserted. Both logic supplies must be 3.3 V and share ground.

## Framing and acknowledgement

Both frames use CRC-8 polynomial `0x07`, initial value zero, over bytes 0-30;
byte 31 is the CRC. Multi-byte values are little-endian.

The link is pipelined. During request sequence N the SN8 streams the status
snapshot prepared after request N-1. Response byte 2 therefore acknowledges
the previous valid request. The first response after S3 boot is accepted only
as synchronization; the second must acknowledge the first request before the
link becomes online. Buzzer and control events have their own sequence fields,
so retrying a process image cannot repeat a side effect.

### S3 -> SN8 process image: 32 bytes

| Byte | Meaning |
|---:|---|
| 0 | `0xA5` sync |
| 1 | version `3` |
| 2 | process sequence |
| 3 | process flags, currently zero |
| 4 | requested heater duty, 0-255 |
| 5 | output bits: bit 0 fan, bit 1 backlight, bit 2 active |
| 6-7 | active-low LED-ring word |
| 8 | local heater safety target C, 35-70 |
| 9 | displayed temperature C |
| 10 | displayed RH |
| 11 | displayed target C, 35-70 |
| 12-14 | hours, minutes, seconds |
| 15 | material index, 0-5 |
| 16 | UI bits: Fahrenheit, CLOSE/keep-dry, display sleep, target reached |
| 17 | selected LCD field, 0-5 |
| 18 | buzzer-event sequence |
| 19 | buzzer pulses, 0-6 |
| 20 | control-event sequence |
| 21 | control bits; bit 0 requests local-fault clear |
| 22 | displayed LED mode: 0 off, 1 default, 2 run |
| 23-30 | reserved, zero |
| 31 | CRC-8 of bytes 0-30 |

Every output and UI value is resent in every frame. Only a complete frame with
valid sync, version, ranges, reserved bits, and CRC renews heater authority.
Malformed, partial, aborted, or CRC-failed frames do not renew the 1.5-second
heartbeat.

### SN8 -> S3 status image: 32 bytes

| Byte | Meaning |
|---:|---|
| 0 | `0x5A` sync |
| 1 | version `3` |
| 2 | last accepted process sequence (pipeline acknowledgement) |
| 3 | SN8 state |
| 4 | sensor/fault/fan/backlight/heater/link/executor flags |
| 5-6 | raw NTC ADC |
| 7-8 | raw humidity ADC |
| 9 | locally derived safety temperature C |
| 10 | locally derived RH |
| 11 | applied heater duty |
| 12 | fault code |
| 13 | valid-process age in 100 ms units |
| 14 | current active-low button bitmap |
| 15-18 | release counters for Start/Stop, Down, Set, Up |
| 19 | applied output flags |
| 20-21 | applied active-low LED word |
| 22-23 | SN8 uptime seconds |
| 24 | local safety target C |
| 25 | displayed temperature C |
| 26 | display-sleep flag |
| 27 | selected field |
| 28 | last process result |
| 29 | SN8 request CRC-error counter |
| 30 | SN8 aborted-frame counter |
| 31 | CRC-8 of bytes 0-30 |

Process results are 0 accepted, 2 invalid sync/value/reserved bits, 3 version
mismatch, 4 rejected by a local safety condition, and 5 request CRC failure.
The S3 separately counts response CRC failures and acknowledgement mismatches.

## Local safety boundary

The SN8 has final authority over the heater. Its only heater-on instruction is
reachable only when all of these are true:

- executor state is running and the local sensor sample is valid;
- fan is commanded on;
- the SN8 main-loop heartbeat is fresh;
- the last fully validated process image is younger than 1.5 seconds;
- local temperature is below 80 C;
- local temperature is below the commanded safety target plus 10 C; and
- commanded duty is non-zero and its PWM phase is active.

Every CS/clock wait inside the software-slave ISR is bounded. A truncated frame,
stuck clock, premature CS release, or unconsumed prior frame immediately sets
heater duty to zero and forces the physical heater output off. Ordinary link
timeout also enters standby, blanks ring/backlight, and retains up to 60 seconds
of fan cooldown after heating. OTA releases all four S3 pins, deliberately
triggering the same local fail-safe.
