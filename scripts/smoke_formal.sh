#!/usr/bin/env bash
# Linux development smoke test for the formal nodes:
# sim_bus + ADC + INS + MC + MFD + BC (+ passive monitor).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="${BIN:-$ROOT/build/bin}"
BUS_PORT="${BUS_PORT:-55553}"
SERIAL_PORT="${SERIAL_PORT:-55554}"
LOG_DIR="$(mktemp -d /tmp/mil1553-formal.XXXXXX)"
PIDS=()

cleanup() {
    for pid in "${PIDS[@]:-}"; do
        kill "$pid" 2>/dev/null || true
    done
    wait 2>/dev/null || true
    echo "logs: $LOG_DIR"
}
trap cleanup EXIT

for exe in sim_bus adc_node ins_node mc_node bc_node mfd_node monitor; do
    if [[ ! -x "$BIN/$exe" ]]; then
        echo "missing binary $BIN/$exe; build first" >&2
        exit 2
    fi
done

"$BIN/sim_bus" --port "$BUS_PORT" >"$LOG_DIR/sim_bus.log" 2>&1 &
PIDS+=("$!")
sleep 0.3

for node in adc ins mc; do
    "$BIN/${node}_node" --bus-port "$BUS_PORT" >"$LOG_DIR/${node}.log" 2>&1 &
    PIDS+=("$!")
done
sleep 0.3

"$BIN/monitor" --port "$BUS_PORT" --plain >"$LOG_DIR/monitor.log" 2>&1 &
PIDS+=("$!")
sleep 0.2

"$BIN/mfd_node" --serial-port "$SERIAL_PORT" --bus-port "$BUS_PORT" --plain >"$LOG_DIR/mfd.log" 2>&1 &
PIDS+=("$!")
sleep 0.2

"$BIN/bc_node" --bus-port "$BUS_PORT" --serial-port "$SERIAL_PORT" \
    >"$LOG_DIR/bc.log" 2>&1 &
PIDS+=("$!")
sleep 2.5

if ! grep -q 'xfer=' "$LOG_DIR/monitor.log"; then
    echo "no 1553 transfers observed" >&2
    cat "$LOG_DIR/monitor.log" >&2
    exit 1
fi
if ! grep -q '\[MFD\] seq=' "$LOG_DIR/mfd.log"; then
    echo "no MFD navigation frames observed" >&2
    cat "$LOG_DIR/mfd.log" >&2
    exit 1
fi
if ! grep -q '\[NODE\] BC' "$LOG_DIR/monitor.log" || ! grep -q '\[NODE\] MFD' "$LOG_DIR/monitor.log"; then
    echo "dashboard node telemetry missing" >&2
    cat "$LOG_DIR/monitor.log" >&2
    exit 1
fi
if grep -q '\[MFD\] seq=0 alpha=0.00' "$LOG_DIR/mfd.log"; then
    echo "MFD observed an empty first frame; BC startup timing needs attention" >&2
    exit 1
fi

echo "formal simulation smoke test passed"
echo "--- bus monitor (first lines) ---"
head -6 "$LOG_DIR/monitor.log"
echo "--- MFD (first lines) ---"
head -4 "$LOG_DIR/mfd.log"
