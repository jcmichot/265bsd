#!/bin/sh
# Fixed addresses immediately after the BRK and X80 entry stubs.
set -eu
for model in brk x80; do
    case "$model" in brk) start=0x8006;; x80) start=0x8003;; esac
    ca65 "bin-src/pccwin/$model.s" -o "out/win$model.o"
    ld65 -t none --start-addr "$start" -o "out/win$model" "out/win$model.o"
    test "$(wc -c < "out/win$model")" -le 512
done
