#!/bin/sh
set -eu
for k in 4 16 64; do
 python3 -u tests/llvm12/bench.py "$1" "$2" "$3" "$k" 'dd if=rows of=dup bs=512' 'awk END{print NR} rows' 'sed -n 1p rows' >"tests/llvm12/cc-$2-$k.log" 2>&1
done
