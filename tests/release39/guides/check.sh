#!/bin/sh
# Run from the 265bsd source directory with the Apple2js dependency tree.
set -eu
dir=$(dirname "$0")
for banks in 1 31; do
    python3 "$dir/check.py" "$1" "$banks"
done
