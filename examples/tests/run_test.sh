#!/usr/bin/env bash

SCRIPT_DIR="$(cd -- "$(dirname -- "$(realpath -- "${BASH_SOURCE[0]}")")" && pwd)"

run_benchmark() {
    local name="$1"
    shift

    printf '\n\033[1;36m── %s ──────────────────\033[0m\n' "$name"

    /usr/bin/time -f $'\n  Real:   %e s\n  Memory: %M KB' "$@"
}

run_benchmark "PYTHON" python3 "$SCRIPT_DIR/$1.py"
run_benchmark "YAPL" yapl "$SCRIPT_DIR/$1.yapl"
