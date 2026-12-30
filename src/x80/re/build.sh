#!/bin/sh
set -eu
for cmd in grep egrep; do
    flags=
    if [ "$cmd" = egrep ]; then flags=-DEXTENDED; fi
    cc65 -t none --cpu 65c02 -Os $flags x80/re/driver.c -o out/$cmd.s
    ca65 out/$cmd.s -o out/$cmd.o
    ld65 -C x80/x.cfg -m out/$cmd.map -o out/bin/$cmd out/xstart.o out/$cmd.o out/libx80.a none.lib
done
# The first page remains resident across a VFS read.
ca65 -D ENGINE x80/re/bridge.s -o out/engine.o
for lib in bre ere; do
    flags=
    if [ "$lib" = ere ]; then flags=-DEXTENDED; fi
    cc65 -t none --cpu 65c02 -Os $flags x80/re/service.c -o out/$lib.s
    ca65 out/$lib.s -o out/$lib.o
    case "$lib" in bre) pages=16 ;; ere) pages=0e ;; esac
    sed 's/start=\$8000,size=\$4000/start=$8200,size=$'"${pages}"'00,fill=yes/' x80/x.cfg >out/re.cfg
    ld65 -C out/re.cfg -m out/$lib.map -o out/$lib out/engine.o out/$lib.o none.lib
done
for name in vi ed awk; do
    ca65 -D "$(echo "$name"|tr a-z A-Z)" x80/re/bridge.s -o out/$name-entry.o
done
