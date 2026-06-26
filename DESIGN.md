# PanaFan_ESPHome — Design

This document describes how the `panafan` ESPHome external component works: the hardware
model, the IR control protocol, the read path (PCF8575 LED/sensor polling → fan state), the
write path (HA call / remote press → IR command queue), and the configuration surface. It is
the reference for anyone editing `esphome/components/panafan/`. Source-review findings and
applied fixes live in `REVIEW.md`.

## What this is

A custom ESPHome `fan` platform (`panafan`) for Panasonic fans with a remote controller
(tested model: **F409M**). Unlike a pure-IR climate component, this one combines two channels:

- **Output (control):** the ESP sends IR commands via `remote_transmitter` (38 kHz carrier).
- **Input (feedback):** the fan's status LEDs are read through a **PCF8575** 16-bit I2C GPIO
  expander, and the swing state is read via an AC-voltage sensor on the swing motor (the F409M
  has no oscillation LED). The ESP can also receive IR via `remote_receiver` and mirror a
  physical-remote press into the command queue.

So the component is a **read-by-polling-LEDs/sensor, write-by-IR, plus IR-receive-mirror**
bridge. It inherits `fan::Fan`, `i2c::I2CDevice`, `remote_base::RemoteTransmittable`, and
`remote_base::RemoteReceiverListener`.

## IR protocol (Panasonic fan)

A single frame is **3 bytes (24 bits)**, LSB-first within each byte. Timing constants
(`panafan.h`):

| Element | Value |
|--------|-------|
| header mark / space | 3650 / 3440 µs |
| bit mark | 900 µs |
| one space | 2615 µs |
| zero space | 850 µs |
| frame end space | 10000 µs |

The four commands and their bytes (`IR_COMMANDS[]`):

| cmd id | constant | bytes | meaning |
|--------|----------|-------|---------|
| 0 | `PANAFAN_CMD_ONOFF` | `0x3B 0x48 0x7C` | power on/off toggle |
| 1 | `PANAFAN_CMD_SPEED` | `0xFB 0x47 0x80` | speed (cycles LOW→MED→HIGH→LOW) |
| 2 | `PANAFAN_CMD_OSCIL` | `0x7B 0x47 0x88` | oscillation toggle |
| 3 | `PANAFAN_CMD_TIMER` | `0xBB 0x47 0x84` | timer (cycles 1h→3h→6h→off) |

`transmit_command(cmd)` emits: header, then for each of the 3 bytes × 8 bits LSB-first a
`mark(900)` + `space(2615 if 1 else 850)`, then a trailing `mark(900)` + `space(10000)`.

`decode_data()` mirrors this exactly (header, 3 bytes LSB-first, optional trailing mark +
frame end), returning the recovered bytes. `on_receive()` decodes a captured frame, matches it
against `IR_COMMANDS[]`, and on a hit mirrors the command into the queue (ON/OFF always; the
others only while the fan is on), then pumps the queue. See REVIEW.md — the receiver was
previously a no-op that swallowed every IR signal.

## Read path — LED / sensor decode (`update_state()`)

Polled every `interval` ms (default 10) while not processing a command. Reads 2 bytes from the
PCF8575 and uses **both**:

```
led_status = (~data[0] & 0xFC);          // bits 2..7 are LEDs (bits 0,1 are buttons)
led_status |= ((~data[1] & 0x80) << 8);  // bit 15 = swing (data[1] bit7 inverted)
```

LED → state map:

| `led_status` bit | LED position | meaning |
|------------------|--------------|---------|
| 2 | led_state[0] | speed HIGH |
| 3 | led_state[1] | speed MEDIUM |
| 4 | led_state[2] | speed LOW |
| 5 | led_state[3] | timer 6H |
| 6 | led_state[4] | timer 3H |
| 7 | led_state[5] | timer 1H |
| 15 | led_state[6] | oscillation ON (via AC voltage sensor, not an LED) |

Speed uses last-wins `if` ladders (one speed LED lit at a time). The timer LEDs are
mutually exclusive on the F409M (1h/3h/6h, one at a time); the code uses sequential `if`s so
the last-matching wins, which is correct since only one is lit. The three timer values map to
`STR_FANTIMER_STR[]` indices 1/2/3 (`"1.0h"`/`"3.0h"`/`"6.0h"`); index 0 is `"---"` (off).

Decoded changes are written to the public `Fan` fields (`state`, `speed`, `oscillating`),
the timer text sensor (`fan_timer_->set_fan_timer`), then `publish_state()` fires if the speed
or oscillation changed.

> **Swing has no LED.** The F409M oscillation state is detected by sensing AC voltage on the
> swing motor (an AC-voltage sensor module drives PCF8575 P17 / `data[1]` bit7). See the
> README wiring section.

## Write path — command queue (`control()` + `process_command()`)

`PanaFan::control(call)` translates a Home Assistant `FanCall` into a sequence of IR commands
queued in `command_queue` (a `std::deque<uint8_t>` of cmd ids):

1. **State:** `off` while on → one ONOFF (0). `on` while off → one ONOFF (0). (On is skipped if
   already on — Panasonic uses a single on/off toggle, unlike the BA8206's separate on/speed.)
2. **Speed** (nested in the on-branch, so the call must carry `state: true`): the fan cycles
   LOW → MED → HIGH → LOW. Count = `newspeed - currspeed`, wrapping with `+3` when
   `newspeed < currspeed` (HIGH(3) → LOW(1) is one press: `1+3-3 = 1`).
3. **Oscillation:** if it differs, one OSCIL (2).

If the queue is non-empty, `processing` is set and `process_command()` pumps it: transmit the
front command via IR, pop, then either a 300 ms gap before the next command (so the fan has
time to register each frame) or — when the queue is empty — a 50 ms `resume_operation` timeout
that re-polls `update_state()` and clears `processing`. `loop()` skips polling while
`processing` is true. `PanaFanSetTimer::press_action` (the "Set Timer" button entity) enqueues
a TIMER command and only kicks the pump if it isn't already running.

The same pump is shared by the IR-receive mirror path: `on_receive()` enqueues a matched
command and kicks the pump identically, so a physical-remote press and an HA command drive the
fan through the same code.

## Configuration surface (`fan.py`)

`CONFIG_SCHEMA = fan.fan_schema(PanaFan).extend(...)` plus `remote_base.REMOTE_TRANSMITTABLE_SCHEMA`
and `i2c_device_schema(0x20)`:

| Key | Default | Effect |
|-----|---------|--------|
| `model` | *(required)* | `f409m` (only the F409M is modeled) |
| `address` | `0x20` | PCF8575 I2C address |
| `interval` | `10` | LED/sensor poll period in ms |
| `receiver_id` | *(optional)* | a `remote_receiver` id; when present, `on_receive` is wired as a listener so the physical remote drives the fan |

`to_code` creates the `PanaFan` plus two companion entities declared via auto-generated IDs:
a `PanaFanTimer` text_sensor ("Timer") publishing the decoded timer label, and a
`PanaFanSetTimer` button ("Set Timer") that pulses the TIMER command. `register_transmittable`
wires the IR transmitter; `register_listener` is called only when `receiver_id` is present.

`DEPENDENCIES = ["remote_transmitter", "i2c"]`; `AUTO_LOAD = ["fan", "remote_base", "i2c",
"text_sensor", "button"]`.

## Known limitations

- **The IR receiver was not hardware-validated on this branch.** The decoder mirrors the
  encoder exactly (proven by the host round-trip test), but a real Panasonic remote's exact
  timings may differ from the component's constants; confirm with a real remote on-device.
  See REVIEW.md.
- **Commands during processing are dropped.** `control()` early-returns when `processing` is
  true; a rapid second change while a sequence is mid-flight is ignored. The LED poll re-syncs
  the true state once the sequence finishes. Not refactored (documented only).
- **Initial `fan_state_` is indeterminate until `setup()` runs** (it sets every field to
  `*_INVALID`); the host unit tests call `setup()` to mirror a real boot.
- `write_gpio()` was dead code (PanaFan controls via IR, not I2C writes); removed on this
  branch. The PCF8575 is read-only here.