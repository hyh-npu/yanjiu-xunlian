#!/usr/bin/env bash
# Linux development smoke test: 1 sim_bus + 3 RTs + 1 BC as five processes.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="${BIN:-$ROOT/build/bin}"
PORT="${PORT:-55553}"
LOG_DIR="$(mktemp -d /tmp/mil1553-smoke.XXXXXX)"
PIDS=()

cleanup() {
    for pid in "${PIDS[@]:-}"; do
        kill "$pid" 2>/dev/null || true
    done
    wait 2>/dev/null || true
    echo "logs: $LOG_DIR"
}
trap cleanup EXIT

if [[ ! -x "$BIN/sim_bus" || ! -x "$BIN/node_demo" ]]; then
    echo "missing binaries under $BIN; build first" >&2
    exit 2
fi

"$BIN/sim_bus" --port "$PORT" >"$LOG_DIR/sim_bus.log" 2>&1 &
PIDS+=("$!")
sleep 0.3

for rt in 1 2 3; do
    "$BIN/node_demo" --role rt --rt "$rt" --port "$PORT" >"$LOG_DIR/rt${rt}.log" 2>&1 &
    PIDS+=("$!")
done
sleep 0.3

if ! "$BIN/node_demo" --role bc --port "$PORT" --count 2 >"$LOG_DIR/bc.log" 2>&1; then
    echo "BC smoke test failed" >&2
    cat "$LOG_DIR/bc.log" >&2
    exit 1
fi

echo "multi-process smoke test passed"
cat "$LOG_DIR/bc.log"
