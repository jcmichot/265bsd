#!/bin/sh
# Usage from the source root: sh tests/loader-profile.sh DEPS DISK LABELS NEW_OUTPUT_DIR [AUX_COUNT ...]
# DISK must be a release disk and LABELS must come from the corresponding build.
set -eu
deps=$1
export TEST_IMAGE="$2"
labels=$3
results=$4
shift 4
if [ "$#" -eq 0 ]; then
    set -- 1 3 7 15 31 63
fi
symbol() {
    awk -v sym="._$1" '$3==sym {print "0x" $2; found=1; exit} END {if(!found)exit 1}' "$labels"
}
PID_ADDR=$(symbol pid)
MAXPROC=$(symbol maxproc)
LEASES=$(symbol leases)
export PID_ADDR MAXPROC LEASES
mkdir "$results"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
# Native PCC runs once per image. Boot its saved disk separately for
# each memory size so compiler state never warms the command benchmark.
PROFILE_DISK="$work/ready.po" python3 tests/pcc32.py "$deps" 7 >"$results/compile.log"
for banks do
    python3 tests/loader-cost.py "$deps" "$work/ready.po" "$banks" >"$results/load-$banks.log"
    python3 tests/brk32-current.py "$deps" "$banks" >"$results/irq-$banks.log"
done
