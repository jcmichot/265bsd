#!/bin/sh
# Run from the current source root, using the disk, labels and BRK32
# sources of the release under test. Each boot uses a private image.
set -eu
if [ "$#" -lt 5 ]; then
    echo "Usage: $0 DEPS SOURCE DISK LABELS NEW_OUTPUT_DIR [AUX_COUNT ...]" >&2
    exit 2
fi
deps=$1
TEST_SOURCE=$2
TEST_IMAGE=$3
labels=$4
dest=$5
shift 5
if [ "$#" -eq 0 ]; then
    set -- 1 3 7 15 31 63
fi
symbol() {
    awk -v sym="._$1" '$3==sym {print "0x" $2; found=1; exit} END {if(!found) exit 1}' "$labels"
}
PID_ADDR=$(symbol pid)
MAXPROC=$(symbol maxproc)
LEASES=$(symbol leases)
export TEST_SOURCE TEST_IMAGE PID_ADDR MAXPROC LEASES
mkdir "$dest"
for banks do
    for dense in 0 1; do
        DENSE_BRK32="$dense" python3 tests/brk32-current.py "$deps" "$banks" \
            >"$dest/irq-$dense-$banks.log"
    done
    for ov in 0 1; do
        PAIR_OVERLAY="$ov" python3 tests/swap-pair.py "$deps" "$banks" \
            >"$dest/pair-$ov-$banks.log"
    done
done
