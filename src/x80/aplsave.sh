#!/bin/sh
set -eu
printf '.import _overlayMain\n.segment "STARTUP"\njmp _overlayMain\n' >out/aplentry.s
ca65 out/aplentry.s -o out/aplentry.o
for name in aplbridge apltext aplvideo aplsave aplindex apldir aplv7 apldos; do
    layout='$8000,size=$2CC0,fill=yes'
    if [ "$name" = aplbridge ]; then layout='$BC00,size=$0400'; fi
    sed "s/\$8000,size=\$4000/$layout/" x80/x.cfg >out/$name.cfg
    cc65 -t none --cpu 65c02 -Os x80/$name.c -o out/$name.s
    ca65 out/$name.s -o out/$name.o
    ld65 -C out/$name.cfg -m out/$name.map -o out/$name out/aplentry.o out/$name.o none.lib
done

# The V7 fast path transfers just twelve 512-byte frames, including BSS.
python3 - <<'PY'
from pathlib import Path
row = next(line for line in Path('out/aplv7.map').read_text().splitlines()
           if line.startswith('BSS '))
if int(row.split()[2], 16) >= 0x9800:
    raise SystemExit("aplv7 exceeds the twelve-frame cache window")
PY
