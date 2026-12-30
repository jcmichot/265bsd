#!/bin/sh
# Use a private SmartPort volume. Check the real V7 output, including vi0's
# code restoration after calling the historical regular expression service.
set -eu
export DEPS="$1"
export BENCHDIR="$(mktemp -d)"
trap 'rm -rf "$BENCHDIR"' EXIT
cd vi2
for banks in 1 31;do
    CASES='range block digits count mix screen oldregex tinyee uemain tinynano naread nawrap' python3 bench.py "$banks"
done
