#!/bin/sh
# ca65 et ld65 sont fournis par cc65.
set -eu
cd "$(dirname "$0")/.."
tempdir=$(mktemp -d)
trap 'rm -rf "$tempdir"' EXIT
mkdir -p bin
for name in smartport mame; do
    set --
    if [ "$name" = mame ]; then set -- -D MAME=1; fi
    ca65 "$@" -o "$tempdir/boot.o" src/boot.s
    ld65 -t none -S 0x0800 -o "bin/$name.bin" "$tempdir/boot.o"
    test "$(wc -c < "bin/$name.bin")" -eq 512
done
