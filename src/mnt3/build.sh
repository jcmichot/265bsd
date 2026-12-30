#!/bin/sh
# Build the three userland tools against the 0.27.39 X80 ABI.
# Keep the release tree unchanged and place all objects in mnt3/out.
set -eu
cd "$(dirname "$0")/.."
out=mnt3/out
mkdir -p "$out"
patch -s -o "$out/tools.c" x80/tools.c <mnt3/tools.patch
cc65 -t none --cpu 65c02 -Os -D BSD65_SOURCE_TREE -D RAW_ARGS \
    x80/lib.c -o "$out/raw.s"
ca65 "$out/raw.s" -o "$out/raw.o"
ca65 x80/start.s -o "$out/start.o"
for name in mount umount df; do
    cc65 -I x80 -t none --cpu 65c02 -Os -D BSD65_SOURCE_TREE -D "CMD_$name" \
        "$out/tools.c" -o "$out/$name.s"
    ca65 "$out/$name.s" -o "$out/$name.o"
    ld65 -C x80/x.cfg -m "$out/$name.map" -o "$out/$name.raw" \
        "$out/start.o" "$out/$name.o" "$out/raw.o" none.lib
done
PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=tools python3 - <<'PY'
from pathlib import Path
from aout import image
out = Path('mnt3/out')
for name, limit in [('mount', 0xb600), ('umount', 0xb800), ('df', 0xb000)]:
    layout = (out / (name + '.map')).read_text().splitlines()
    end = next(int(line.split()[2], 16) for line in layout if line.startswith('BSS '))
    if end >= limit:
        raise SystemExit(f'{name} overlaps its work buffer at {limit:04x}')
    (out / name).write_bytes(image((out / (name + '.raw')).read_bytes(), 4))
PY
