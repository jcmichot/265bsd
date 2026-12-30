#!/bin/sh
# Run from the source root, after PROFILE_DIR=... sh rebuild.sh.
set -eu
deps=${1:?Apple2js dependency directory}
profile=${2:?Profile directory}
image=265bsd-02734.po
logs=${3:-tests/results/bash205}
mkdir -p "$logs"
pids=""
run_case() {
    label=$1
    shift
    "$@" >"$logs/$label.log" 2>&1 &
    pids="$pids $!"
}
for banks in 1 64; do
    run_case bank$banks python3 tests/gnu-aux.py "$deps" "$banks" "$profile"
done
for test in pipe array; do
    run_case "$test" env GNU_CASE="$test" python3 tests/gnu-aux.py "$deps" 64 "$profile"
done
for test in terminal dual-session; do
    run_case "$test" python3 "tests/bash205/$test.py" "$deps" "$image"
done
run_case busy env TEST_BUSY=1 python3 tests/gnu-bench.py "$deps" "$image"
status=0
for pid in $pids; do
    wait "$pid" || status=1
done
exit "$status"
