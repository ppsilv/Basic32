#!/bin/sh
# End-to-end command-line smoke tests for the BASIC-32 executable.
set -eu

BASIC32=${BASIC32:-./build/basic32}


help=$("$BASIC32" --help)
case "$help" in
    *"Usage: basic32"*) ;;
    *) echo "FAIL: help output has no usage line" >&2; exit 1 ;;
esac

hello=$("$BASIC32" examples/hello.bas)
[ "$hello" = "OLA MUNDO!" ] || {
    echo "FAIL: source execution output mismatch: $hello" >&2
    exit 1
}

compiled=build/cli_stage20_smoke.b32
$BASIC32 -c -o "$compiled" examples/hello.bas
[ -s "$compiled" ] || {
    echo "FAIL: compile-only did not create bytecode" >&2
    exit 1
}

bytecode=$("$BASIC32" "$compiled")
[ "$bytecode" = "OLA MUNDO!" ] || {
    echo "FAIL: bytecode execution output mismatch: $bytecode" >&2
    exit 1
}

dump=$("$BASIC32" --dump-bytecode "$compiled")
case "$dump" in
    *"Bytecode listing"*) ;;
    *) echo "FAIL: bytecode dump did not print a listing" >&2; exit 1 ;;
esac

status=0
$BASIC32 --unknown-option >/dev/null 2>&1 || status=$?
[ "$status" -eq 2 ] || {
    echo "FAIL: unknown option returned $status instead of 2" >&2
    exit 1
}

echo "PASS: 6 CLI smoke test groups completed."
