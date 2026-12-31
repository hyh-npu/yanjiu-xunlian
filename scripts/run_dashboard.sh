#!/usr/bin/env bash
# Start the whole formal simulation and attach the live system dashboard TUI.
# Ctrl-C stops the dashboard and all child processes.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="${BIN:-$ROOT/build/bin}"
BUS_PORT="${BUS_PORT:-55553}"
SERIAL_PORT="${SERIAL_PORT:-55554}"
RUN_DIR="${RUN_DIR:-$ROOT/artifacts/tui-run-$(date +%Y%m%d-%H%M%S)}"
PIDS=()

cleanup() {
    for pid in "${PIDS[@]:-}"; do
        kill "$pid" 2>/dev/null || true
    done
    wait 2>/dev/null || true
    echo "logs saved in: $RUN_DIR"
}
trap cleanup EXIT

mkdir -p "$RUN_DIR"
for exe in sim_bus adc_node ins_node mc_node bc_node mfd_node monitor; do
    if [[ ! -x "$BIN/$exe" ]]; then
        echo "missing binary $BIN/$exe; build first" >&2
        exit 2
    fi
done

"$BIN/sim_bus" --port "$BUS_PORT" >"$RUN_DIR/sim_bus.log" 2>&1 &
PIDS+=("$!")
sleep 0.3

for node in adc ins mc; do
    "$BIN/${node}_node" --bus-port "$BUS_PORT" >"$RUN_DIR/${node}.log" 2>&1 &
    PIDS+=("$!")
done
sleep 0.3

"$BIN/mfd_node" --serial-port "$SERIAL_PORT" --bus-port "$BUS_PORT" --plain \
    >"$RUN_DIR/mfd.log" 2>&1 &
PIDS+=("$!")
sleep 0.3

"$BIN/bc_node" --bus-port "$BUS_PORT" --serial-port "$SERIAL_PORT" \
    >"$RUN_DIR/bc.log" 2>&1 &
PIDS+=("$!")
sleep 0.3

exec 2>"$RUN_DIR/dashboard.stderr"
"$BIN/monitor" --port "$BUS_PORT"
