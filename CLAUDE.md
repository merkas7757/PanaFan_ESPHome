# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this
repository.

## What this is

`PanaFan_ESPHome` is an **ESPHome external custom component** (`fan` platform, name
`panafan`) for Panasonic fans with a remote controller (tested model: **F409M**). It is not
part of the ESPHome firmware toolchain — it is a drop-in component users load via
`external_components` into their own configs. The ESPHome platform source it targets lives in
the sibling `../esphome/` directory; follow `../esphome/CLAUDE.md` for the platform's coding
conventions (C++ style, codegen patterns, embedded heap-allocation rules). This file only
documents what is specific to this component.

The component bridges three channels: **IR output** via `remote_transmitter`, **status
feedback** by polling the fan's LEDs (and the swing-motor AC-voltage sensor) through a
**PCF8575** I2C GPIO expander, and **IR receive** via `remote_receiver` (a physical-remote
press is mirrored into the command queue). It inherits `fan::Fan`, `i2c::I2CDevice`,
`remote_base::RemoteTransmittable`, and `remote_base::RemoteReceiverListener`.

## Repository layout

```
esphome/
├── test-fan.yaml                 # Example config (ESP8266 + PCF8575 + IR on GPIO14)
└── components/panafan/
    ├── __init__.py                # empty (required so ESPHome loads the component)
    ├── fan.py                     # CONFIG_SCHEMA + to_code (codegen) — the platform entrypoint
    ├── panafan.h                   # IR timings, IR_COMMANDS, FanState, PanaFan + timer/settimer classes
    └── panafan.cpp                 # setup / update_state (LED decode) / control / process_command / decode_data / on_receive / transmit_command
tests/                             # Off-device test suite (added on feature/review-tests-docs)
├── config_matrix/                #   A1 — `esphome config` across option combos
├── host_unit_tests/               #   A2 — component compiled against stubs; IR round-trip + decode + LED decode
├── run_all.sh / TEST_ENVIRONMENT.md
DESIGN.md                          # IR protocol, LED/sensor map, command-queue state machine
REVIEW.md                          # source-review findings + fixes applied on this branch
```

## Key concepts when editing

- **IR protocol** (see DESIGN.md): a single 3-byte (24-bit) LSB-first frame; the four command
  byte sequences are in `IR_COMMANDS[]`. `transmit_command()` encodes, `decode_data()` decodes
  (they must stay mirror images — the host round-trip test guards this), and `on_receive()`
  matches a captured frame against `IR_COMMANDS[]` and mirrors it into `command_queue`.
- **Read path — `update_state()`**: polls 2 bytes from the PCF8575 every `interval` ms;
  `data[0]` bits 2–7 are the speed/timer LEDs (active-low, so inverted), `data[1]` bit7 is the
  swing state (via the AC-voltage sensor). Decodes to speed / oscillation / timer each poll.
- **Write path — `control()` + `process_command()`**: a `FanCall` → `std::deque<uint8_t>` of
  cmd ids (ONOFF/SPEED/OSCIL/TIMER); the pump transmits each via IR with a 300 ms gap. `loop()`
  skips polling while `processing` is true.
- **Speed wrap**: the fan cycles LOW→MED→HIGH→LOW; count = `newspeed - currspeed` with `+3`
  wrap when `newspeed < currspeed`. The speed path is nested in `control()`'s `state=true`
  branch, so a speed-only call must also carry `state: true`.
- `to_code` auto-creates a `PanaFanTimer` text_sensor ("Timer") and a `PanaFanSetTimer`
  button ("Set Timer") from generated IDs; `register_listener` is wired only when
  `receiver_id` is present.

## Common tasks

- **Validate the example config** (from the workspace root, venv active):
  `esphome config PanaFan_ESPHome/esphome/test-fan.yaml` (needs a `secrets.yaml` next to it
  for the `!secret` refs).
- **Compile:** `esphome compile PanaFan_ESPHome/esphome/test-fan.yaml`.
- **Run the off-device tests:** `bash PanaFan_ESPHome/tests/run_all.sh`
  (A1 config matrix + A2 host unit tests). See `tests/TEST_ENVIRONMENT.md`.

## License

Apache 2.0 (headers in each source file). Maintenance is voluntary; the README links to a
"Buy Me A Coffee" page.