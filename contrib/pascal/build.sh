#!/bin/sh
# Build the classic X80 drivers, compiler passes and native ld objects.
# The same script works in the source tree and in rebuild.sh's staging area.
set -eu
root=$(pwd)
output=${1:-"$root/out/pascal"}
case "$output" in
    /*) ;;
    *) output="$root/$output" ;;
esac
export PYTHONDONTWRITEBYTECODE=1
cd ports/pascal
python3 build.py "$root" "$output"
runtime() {
    python3 runtime.py "$root" "$output" "$@"
}
runtime
runtime -D TEXTIO
runtime -D MATHLIB
runtime -D TEXTIO -D MATHLIB
runtime -D SETLIB
runtime -D KEYLIB
runtime -D SETLIB -D TEXTIO
runtime -D NUMERIC
runtime -D NUMERIC -D NUMFILE
runtime -D NUMERIC -D SETLIB -D EXTNUM
