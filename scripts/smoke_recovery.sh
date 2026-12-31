#!/usr/bin/env bash
set -eu
logs=$(mktemp -d)
pids=()
cleanup() {
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; done
    wait || true
    echo "logs: $logs"
}
trap cleanup EXIT
start() {
    local name=$1
    shift
    "$BIN/$name" "$@" >>"$logs/$name" 2>&1 &
    last=$!
    pids+=("$last")
}
expect() {
    local line
    for _ in {1..60}; do
        line=$(tail -1 "$logs/mfd_node")
        if [[ $line =~ $1 ]]; then echo "$line"; return; fi
        sleep .1
    done
    echo "Expected $1, got $line" >&2
    exit 1
}
start sim_bus --port "$BUS_PORT"
sleep .3
start mfd_node --serial-port "$SERIAL_PORT" --plain "${@}"
sleep .2
start bc_node --bus-port "$BUS_PORT" --serial-port "$SERIAL_PORT"
expect 'ADC INVALID.*INS INVALID.*MC INVALID'
nodes=(adc_node ins_node mc_node)
patterns=('ADC INVALID.*pitch=.*wp=' 'alpha=.*INS INVALID.*wp=' 'alpha=.*pitch=.*MC INVALID')
for i in 0 1 2; do
    start "${nodes[i]}" --bus-port "$BUS_PORT"
    rt[i]=$last
done
good='alpha=.*pitch=.*wp='
expect "$good"
for i in 0 1 2; do
    kill "${rt[i]}"
    wait "${rt[i]}" || true
    unset 'pids[i+3]'
    expect "${patterns[i]}"
    start "${nodes[i]}" --bus-port "$BUS_PORT"
    expect "$good"
done
