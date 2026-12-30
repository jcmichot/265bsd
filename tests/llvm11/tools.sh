#!/bin/sh
set -eu
d=$1
export TMPDIR="$d"
for b in 1 31;do
    for r in 1 2 3;do
        for p in stock llvm;do
            python3 -u tests/llvm11/utils.py "$d/$p.po" "$b" "$2" >"tests/llvm11/$p-$b-$r.log" 2>&1
        done
    done
done
