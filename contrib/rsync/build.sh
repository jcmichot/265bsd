#!/bin/sh
# Execute from the root of the unpacked hybrid tree.
set -eu
d=rsync
mkdir -p "$d/cc"
ca65 "$d/fast.s" -o "$d/cc/fast.o"
ca65 x80/start.s -o "$d/cc/start.o"
for name in x80/lib "$d/rsync"; do
    obj="$d/cc/${name##*/}"
    cc65 -I x80 -D BSD65_SOURCE_TREE -t none --cpu 65c02 -Os "$name.c" -o "$obj.s"
    ca65 "$obj.s" -o "$obj.o"
done
cd "$d/cc"
ld65 -C ../../x80/x20.cfg -m rsync.map -o raw start.o fast.o rsync.o lib.o none.lib
python3 ../install.py
