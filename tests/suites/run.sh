#!/bin/sh
set -eu
mkdir -p suites/log
for bank in 1 31; do
 for suite in kr ansi arec pas f77; do
   python3 suites/bench.py "$1" "$bank" "$2" "$suite" >"suites/log/$3-$bank-$suite" 2>&1 &
 done
 wait
 for suite in kr ansi arec pas f77; do grep -q "^OUTPUT " "suites/log/$3-$bank-$suite" || exit 1; done
done
grep RESULT suites/log/"$3"-*
