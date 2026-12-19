#!/bin/sh
set -eu
mkdir -p boot
count=$(python3 -c 'print(open("265bsd-025.po","rb").read(135)[134])')
cl65 -t none --cpu 65c02 --start-addr 0x0800 --asm-define BLOCKS="$count" -o launch.bin tools/launch.s
python3 - <<'PY'
from pathlib import Path
boot=Path("launch.bin").read_bytes()
assert boot[160:164]==b"BSD6" and 1<=boot[134]<=50
with open("boot/START.PO","wb") as disk:
    disk.write(boot)
    disk.truncate(8*1024*1024)
PY
