#!/bin/sh
# Usage: sh tests/pcc-ext/compare.sh DEPS BASELINE_IMAGE EMPTY_LOG_DIR
# Run from the project root. Each harness clones the input disk.
set -eu
deps=$1
baseline=$2
root=$3
mkdir "$root"
mkdir "$root/ref2710" "$root/fin2710"
for banks in 1 3 7 15 31 63; do
    TEST_IMAGE="$baseline" python3 tests/pcc-symbols.py "$deps" "$banks" >"$root/results279-$banks"
    python3 tests/pcc-symbols.py "$deps" "$banks" >"$root/timing2710-$banks"
    python3 tests/kr-current/run.py "$deps" small --image "$baseline" \
        --cases-dir tests/pcc-ext --banks "$banks" --full-copy >"$root/ref2710/$banks"
    for source in tests/pcc-ext/*.c; do
        name=$(basename "$source" .c)
        python3 tests/kr-current/run.py "$deps" "$name" --cases-dir tests/pcc-ext \
            --banks "$banks" --full-copy >"$root/fin2710/$banks-$name"
    done
done
python3 tests/pcc-ext/report.py "$root"
