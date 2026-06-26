#!/usr/bin/env bash
# Run all OFF-DEVICE panafan tests and report.
#   A1 — config validation matrix (esphome config across option combos)
#   A2 — host unit tests (compiles the component against stubs, exercises IR round-trip,
#        on_receive matching, decode rejection, and the LED decode)
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
VENV="${PANAFAN_VENV:-/home/hoangminh/AgentsWork/Claude/HA/esphome/.venv}"
# shellcheck disable=SC1091
source "$VENV/bin/activate" 2>/dev/null || { echo "venv not found at $VENV (set PANAFAN_VENV)"; exit 1; }

pass=0; fail=0
run() { # run <label> <command...>
  local label="$1"; shift
  echo "==================== $label ===================="
  if "$@"; then echo "RESULT: $label PASS"; pass=$((pass+1)); else echo "RESULT: $label FAIL"; fail=$((fail+1)); fi
}

# A1 — config validation matrix
run "A1-config-matrix" bash "$HERE/config_matrix/run.sh"

# A2 — host unit tests (needs g++; no venv strictly required but harmless)
if command -v g++ >/dev/null 2>&1; then
  run "A2-host-unit-tests" bash "$HERE/host_unit_tests/build.sh"
else
  echo "==================== A2-host-unit-tests (skipped: needs g++) ===================="
fi

echo "========================================"
echo "off-device results: PASS=$pass FAIL=$fail"
[ "$fail" -eq 0 ]