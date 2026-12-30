#!/bin/sh
# Run after the WIP8 Pascal/Fortran suite build from the 265bsd root.
set -eu
python3 suites/build.py cksum strings lex yacc
python3 suites/brk10.py sum wc fgrep sort uniq cmp
python3 suites/build.py grep dd tar find make awk
python3 suites/sed11.py
for f in tests/llvm12/bin/*;do
    cmp "$f" "suites/work/$(basename "$f")"
done
