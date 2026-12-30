#!/bin/sh
set -eu
for k in 4 16 64; do
 python3 -u tests/llvm12/bench.py "$1" "$2" "$3" "$k" >"tests/llvm12/$4-$2-$k.log" 2>&1
done
