#!/bin/sh
# The two overlays share the exact same linked addresses for SHARED.
set -eu
dir=x80/sed
sed 's/start=\$8000,size=\$3400/start=$8100,size=$3300,fill=yes/' "$dir/sed.cfg" >out/sedrun.cfg
ca65 "$dir/start.s" -o out/sedstart.o
ca65 -D RUN "$dir/start.s" -o out/sedentry.o
for pass in 0 1; do
    cc65 -t none --cpu 65c02 -Os "$dir/sed$pass.c" -o "out/sed$pass.s"
    ca65 "out/sed$pass.s" -o "out/sed$pass.o"
done
ld65 -C "$dir/sed.cfg" -m out/sed0.map -o out/bin/sed out/sedstart.o out/sed0.o none.lib
ld65 -C out/sedrun.cfg -m out/sed1.map -o out/sedrun out/sedentry.o out/sed1.o none.lib
test "$(wc -c <out/sedrun)" -eq 13056
python3 - <<'PY'
from pathlib import Path
def shared(i):
    asm=Path('out/sed%d.s'%i).read_text()
    return asm.split('.segment\t"SHARED"')[1].split('.segment')[0]
assert shared(0)==shared(1), 'sed shared layout mismatch'
PY
