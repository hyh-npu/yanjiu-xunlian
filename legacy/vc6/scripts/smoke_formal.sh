#!/usr/bin/env bash
# C++98 compatibility build smoke test. Keeps the transport on TCP because the
# Linux validation host has no Windows COM port.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="${BIN:-$ROOT/build/bin}"
BUS_PORT="${BUS_PORT:-56553}"
SERIAL_PORT="${SERIAL_PORT:-56554}"
LOG_DIR="$(mktemp -d /tmp/mil1553-vc6.XXXXXX)"
PIDS=()
cleanup() {
    for pid in "${PIDS[@]:-}"; do kill "$pid" 2>/dev/null || true; done
    wait 2>/dev/null || true
    echo "logs: $LOG_DIR"
}
trap cleanup EXIT
for exe in sim_bus adc_node ins_node mc_node bc_node mfd_node; do
    [[ -x "$BIN/$exe" ]] || { echo "missing $BIN/$exe" >&2; exit 2; }
done
"$BIN/sim_bus" --port "$BUS_PORT" >"$LOG_DIR/sim_bus.log" 2>&1 & PIDS+=("$!")
sleep 0.3
for node in adc ins mc; do
    "$BIN/${node}_node" --bus-port "$BUS_PORT" >"$LOG_DIR/${node}.log" 2>&1 & PIDS+=("$!")
done
sleep 0.3
"$BIN/mfd_node" --serial-port "$SERIAL_PORT" >"$LOG_DIR/mfd.log" 2>&1 & PIDS+=("$!")
sleep 0.2
"$BIN/bc_node" --bus-port "$BUS_PORT" --serial-port "$SERIAL_PORT" >"$LOG_DIR/bc.log" 2>&1 & PIDS+=("$!")
sleep 2.5
grep -q '\[MFD\] seq=' "$LOG_DIR/mfd.log" || { cat "$LOG_DIR/mfd.log" >&2; exit 1; }
grep -q '\[BC\] seq=' "$LOG_DIR/bc.log" || { cat "$LOG_DIR/bc.log" >&2; exit 1; }
echo "legacy C++98 formal smoke test passed"
