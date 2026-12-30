#!/bin/sh
set -eu
mkdir -p out/cs
python3 - <<'PY' >out/cs/link.ld
for i in range(32):
    print('__rc%d = %d;' % (i,64+i))
print('SECTIONS { .text 0x8100 : { *(.entry) *(.text*) *(.rodata*) *(.data*) } }')
PY
mos-clang -mcpu=mos65c02 -Oz -ffreestanding -c native/udp.c -o out/cs/udp.o
ld.lld -T out/cs/link.ld -e client -o out/cs/udp.elf out/cs/udp.o
llvm-objcopy -O binary out/cs/udp.elf out/cs/udp.bin
python3 - <<'PY'
from pathlib import Path
import subprocess
from aout import image
p=Path('out/cs')
labels={row.split()[2]:int(row.split()[1],16) for row in Path('out/labels').read_text().splitlines() if row.startswith('al ')}
subprocess.run(['cl65','-t','none','--cpu','65c02','--start-addr','0x8000',
    '--asm-define','api='+str(labels['._api']),'--asm-define','print='+str(labels['._text']),
    '-o',str(p/'start.bin'),'native/start.s'],check=True)
stub=(p/'start.bin').read_bytes()
assert len(stub)<=256
raw=stub.ljust(256,b'\0')+(p/'udp.bin').read_bytes()
assert len(raw)<0x1e00
Path('out/bin/csudp').write_bytes(image(raw,4))
PY
