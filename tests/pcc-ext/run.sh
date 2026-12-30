#!/bin/sh
# From the project root, pass the Apple2js dependencies as argument one.
set -eu
deps=$1
for banks in 1 3 7 15 31 63; do
    echo "AUX banks $banks"
    python3 tests/kr-current/run.py "$deps" --cases-dir tests/pcc-ext --full-copy --banks "$banks"
done
