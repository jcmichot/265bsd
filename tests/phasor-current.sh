#!/bin/sh
# Apple2js with a register-level dual VIA fixture. No audio emulation.
set -eu
deps=$(cd "$1" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export IMAGE="$PWD/${BSD65_IMAGE:-265bsd-02716.po}" TIMER=2 PREFERENCE=2
cp tests/test-apple2js.cjs "$tmp/boot.cjs"
ln -s "$deps" "$tmp/deps"
cd "$tmp"
for mode in native compatible; do
    PHASOR_MODE=$mode MB_SLOT=1 EVENT_TEST=2 node boot.cjs --console
done
PHASOR_MODE=native MB_SLOT=5 EVENT_TEST=2 BANKS=64 node boot.cjs --console
PHASOR_MODE=native MB_SLOT=5 MB_SILENT=1 EVENT_TEST=0 node boot.cjs --console
PHASOR_MODE=native MB_SLOT=2 MB_MIRROR=1 EVENT_TEST=0 node boot.cjs --console
