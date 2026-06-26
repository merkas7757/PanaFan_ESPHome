# PanaFan_ESPHome — Testing

This branch (`feature/review-tests-docs`) adds an off-device test suite under `tests/` plus
this overview. The component source lives in `esphome/components/panafan/`; the test configs
pull it in via `external_components: source: ../../../esphome/components`.

Both scenarios here are **off-device** (no ESP, no Panasonic fan, no PCF8575, no IR hardware).
They run on this machine in seconds.

## One-time environment setup

The off-device tests use the ESPHome toolchain (the `esphome` CLI) and a C++ compiler. Set up
the workspace dev venv once — full details are in the workspace `DEV_ENVIRONMENT.md`:

```bash
# Python 3.11+ venv at the workspace root (NOT this repo) with esphome installed editable
# from the sibling esphome/ platform source.
python3.11 -m venv /home/hoangminh/AgentsWork/Claude/HA/esphome/.venv
source /home/hoangminh/AgentsWork/Claude/HA/esphome/.venv/bin/activate
pip install --upgrade pip setuptools wheel
pip install -e /home/hoangminh/AgentsWork/Claude/HA/esphome/esphome
```

The run scripts default to that venv; override with `PANAFAN_VENV=/path/to/venv` if yours
lives elsewhere. Additional per-scenario needs:

- **A2 (host unit tests)**: a host `g++` (standard on this machine). No venv needed for A2
  itself, but having it doesn't hurt.

## Scenario index

| # | Scenario | Dir | What it tests | Run |
|---|----------|-----|---------------|-----|
| A1 | config validation matrix | `tests/config_matrix/` | `CONFIG_SCHEMA` + `to_code` (fan + timer text_sensor + settimer button + transmittable + optional receiver listener) across `receiver_id`/`interval` combos | `bash tests/config_matrix/run.sh` |
| A2 | host unit tests | `tests/host_unit_tests/` | `transmit_command()` → `decode_data()` IR round-trip for all 4 commands; `on_receive()` matching + queue-mirroring (ONOFF always, others only while on) + rejection of bogus frames; `decode_data()` malformed-frame rejection; `update_state()` PCF8575 LED → state decode (speed/osc/timer) | `bash tests/host_unit_tests/build.sh` |

Run both at once:

```bash
bash tests/run_all.sh
```

## Recommended order

1. `bash tests/run_all.sh` — off-device baseline (A1 + A2). Everything should pass.
2. If editing the component, re-run `run_all.sh`; A2's IR round-trip guards the
   encoder/decoder pair (the receiver was previously a no-op), and A1 catches schema/codegen
   breaks.

## Notes

- The host unit tests compile the **reviewed** component (`panafan.cpp`) unmodified against
  minimal ESPHome stubs in `tests/host_unit_tests/stubs/` (the stubs shadow the real headers
  on the include path; the `RemoteReceiveData` stub is a faithful reimplementation so the real
  decode logic runs unchanged). `update_state()`, `decode_data()`, `transmit_command()`, and
  `on_receive()` were moved from `private` to `protected` solely so a test subclass can
  re-expose them; they are not part of the public API and runtime callers are unchanged.
- The IR round-trip is a transmit→receive loopback on the host: it proves the rewritten
  decoder mirrors the encoder exactly. Matching a *physical* Panasonic remote (whose exact
  timings may vary from the component's constants) is not asserted here and should be
  confirmed on-device with a real remote (see REVIEW.md "not hardware-validated").
- `secrets.yaml` (Wi-Fi creds) is gitignored; the matrix configs omit wifi/api/ota entirely
  so no secrets are needed for A1. The example `esphome/test-fan.yaml` does use `!secret`;
  supply a `secrets.yaml` next to it (or substitute values) before compiling that config.
- See `DESIGN.md` for the IR protocol, the LED decode map, and the command-queue state
  machine, and `REVIEW.md` for the source-review findings and fixes applied on this branch.