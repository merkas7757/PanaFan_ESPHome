#!/usr/bin/env python3
"""Generate a curated matrix of panafan config YAMLs for off-device validation.

Each generated config exercises a different combination of the panafan component's options
(receiver_id present/absent, poll interval), so `esphome config` can confirm the schema and
codegen (to_code: fan + timer text_sensor + settimer button + transmittable + optional
listener wiring) work across the board. Configs intentionally omit wifi/api/ota so no secrets
are required and no toolchain is needed.

Run:  python3 generate.py
Output: ./configs/matrix_<NN>_<slug>.yaml
"""
from __future__ import annotations
import os

HERE = os.path.dirname(os.path.abspath(__file__))

# (has_receiver_id, interval)
CASES = [
    # 0 - with receiver, default interval (10)
    (True,  10),
    # 1 - without receiver (transmit-only), default interval
    (False, 10),
    # 2 - with receiver, longer interval
    (True,  100),
    # 3 - without receiver, longer interval
    (False, 100),
]

HEADER = """\
esphome:
  name: "panafan-matrix-{idx:02d}"
  friendly_name: "PanaFan Matrix {idx:02d}"
  min_version: 2024.11.0
  name_add_mac_suffix: false

external_components:
  - source: ../../../esphome/components

esp8266:
  board: esp01_1m

logger:

remote_receiver:
  pin:
    number: GPIO14
    inverted: true
    mode:
      output: true
      open_drain: true
    allow_other_uses: true
  tolerance: 55%
  id: ir_receiver
  buffer_size: 2kb

remote_transmitter:
  carrier_duty_percent: 50%
  pin:
    number: GPIO14
    inverted: true
    mode:
      output: true
      open_drain: true
    allow_other_uses: true

i2c:
  sda: GPIO04
  scl: GPIO05
  scan: true
  id: bus_a
  frequency: 800kHz

fan:
  - platform: panafan
    model: f409m
    id: my_fan
    name: "Fan Controller {idx:02d}"
    address: 0x20
    i2c_id: bus_a
"""

def slug(c):
    has_rx, interval = c
    parts = []
    parts.append("rx" if has_rx else "norx")
    parts.append(f"int{interval}")
    return "_".join(parts)

def extra_block(c):
    has_rx, interval = c
    lines = []
    if has_rx:
        lines.append("    receiver_id: ir_receiver")
    lines.append(f"    interval: {interval}")
    return "\n".join(lines)

def main():
    out_dir = os.path.join(HERE, "configs")
    os.makedirs(out_dir, exist_ok=True)
    manifest = []
    for i, c in enumerate(CASES):
        body = HEADER.format(idx=i) + extra_block(c) + "\n"
        fname = f"matrix_{i:02d}_{slug(c)}.yaml"
        with open(os.path.join(out_dir, fname), "w") as f:
            f.write(body)
        manifest.append((fname, c))
    with open(os.path.join(HERE, "configs", "MATRIX.txt"), "w") as f:
        for fname, c in manifest:
            f.write(f"{fname}\t{c}\n")
    print(f"Generated {len(manifest)} configs in {out_dir}")

if __name__ == "__main__":
    main()