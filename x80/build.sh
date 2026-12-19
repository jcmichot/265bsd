#!/bin/sh
set -eu
mkdir -p out/bin
sh x80/sed/build.sh
ca65 x80/start.s -o out/xstart.o
cc65 -t none --cpu 65c02 -Os x80/lib.c -o out/xlib.s
ca65 out/xlib.s -o out/xlib.o
rm -f out/libx80.a
ar65 a out/libx80.a out/xlib.o
sh x80/re/build.sh
cc65 -t none --cpu 65c02 -Os x80/time95.c -o out/time95.s
ca65 out/time95.s -o out/time95.o
ar65 a out/libx80.a out/time95.o
ca65 x80/wait.s -o out/wait.o
ar65 a out/libx80.a out/wait.o
python3 pcc65/crossdecl.py
for name in mkfifo env printenv lex yacc console sha1 sha256 cksum dmesg kill killall dd hd od file make ar ranlib newfs nm tar man prodos ping ls find cc pcc pcc1 pcc16 pccg16 pccpack pccx pccw pcc2 c4rt test date du uptime;do
    case "$name" in cc|pcc*) src=out/cross/x80 ;; *) src=x80 ;; esac
    cc65 -t none --cpu 65c02 -Os "$src/$name.c" -o out/x$name.s
    ca65 out/x$name.s -o out/x$name.o
    ld65 -C x80/x.cfg -m out/$name.map -o out/bin/$name out/xstart.o out/x$name.o out/libx80.a none.lib
done
cl65 -t none --cpu 65c02 -Os -C x80/x.cfg -o out/shparse out/xstart.o bash/shparse.c
python3 bash/arrays205.py
cl65 -t none --cpu 65c02 -Os -C x80/x.cfg -o out/b2lex out/xstart.o bash/lex205.c
cc65 -t none --cpu 65c02 -Os bash/parser.c -o out/xbash.s
ca65 out/xbash.s -o out/xbash.o
ld65 -C x80/x.cfg -m out/bash.map -o out/bin/bash out/xstart.o out/xbash.o none.lib
# Separate executable, sharing only the BSD adapter with the older shell.
cc65 -t none --cpu 65c02 -Os -D BASH205 bash/parser.c -o out/bash205.s
ca65 out/bash205.s -o out/bash205.o
ld65 -C x80/x.cfg -m out/bash205.map -o out/bash205 out/xstart.o out/bash205.o none.lib
mv out/bin/c4rt out/c4rt
mv out/bin/prodos out/prodos
# Variante du démarrage conservant la ligne brute pour write et append.
cc65 -t none --cpu 65c02 -Os -D RAW_ARGS x80/lib.c -o out/raw.s
ca65 out/raw.s -o out/raw.o
cc65 -t none --cpu 65c02 -Os x80/awk.c -o out/xawk.s
ca65 out/xawk.s -o out/xawk.o
ld65 -C x80/x.cfg -m out/awk.map -o out/bin/awk out/awk-entry.o out/xawk.o out/raw.o none.lib
for name in pcopy fsck df write append save mv ln mkfile diskerr diskcheck disk mount umount cards swap cache help; do
    cmd=$name; if [ "$cmd" = pcopy ]; then cmd=cp; fi
    cc65 -t none --cpu 65c02 -Os -D "CMD_$cmd" x80/tools.c -o out/x$name.s
    ca65 out/x$name.s -o out/x$name.o
    ld65 -C x80/x.cfg -m out/$name.map -o out/bin/$name out/xstart.o out/x$name.o out/raw.o none.lib
done
mv out/bin/pcopy out/pcopy
# Le vérificateur utilise $9A00–$BFFF comme mémoire de travail.
python3 - <<'PY'
from pathlib import Path
for name,limit in [('fsck',0x9800),('diskcheck',0xb000),('mkfile',0xb000),('df',0xb000)]:
    end=next(int(s.split()[2],16) for s in Path('out/'+name+'.map').read_text().splitlines() if s.startswith('BSS '))
    assert end<limit,(name,hex(end))
PY
ca65 x80/row.s -o out/row.o
cc65 -t none --cpu 65c02 -Os x80/vi.c -o out/xvi.s
# Share repeated straight-line 65C02 sequences and retain four text pages.
python3 outline.py out/xvi.s
ca65 out/xvi.s -o out/xvi.o
ld65 -C x80/vi.cfg -m out/vi.map -o out/bin/vi out/vi-entry.o out/xvi.o out/row.o none.lib
for name in ed; do
    cc65 -t none --cpu 65c02 -Os -D "CMD_$name" x80/editor.c -o out/x$name.s
    ca65 out/x$name.s -o out/x$name.o
    ld65 -C x80/editor.cfg -m out/$name.map -o out/bin/$name out/ed-entry.o out/x$name.o out/row.o none.lib
    python3 - "$name" <<'PY'
from pathlib import Path
import sys
end=next(int(s.split()[2],16) for s in Path('out/'+sys.argv[1]+'.map').read_text().splitlines() if s.startswith('DATA '))
start=next(int(s.split()[1],16) for s in Path('out/'+sys.argv[1]+'.map').read_text().splitlines() if s.startswith('SAVE '))
assert start==0x7300
size=next(int(s.split()[3],16) for s in Path('out/'+sys.argv[1]+'.map').read_text().splitlines() if s.startswith('SAVE '))
assert end<0xa000,hex(end)
PY
done
python3 x80/opcodes.py
cl65 -t none -C app.cfg -o out/bankcore x80/bank.s
ca65 -D PARSER=1 x80/bank.s -o out/bankparse.o
ld65 -C app.cfg -o out/bankparse out/bankparse.o
for name in as ld bld osplit cpp cc1 strip; do
    cc65 -I out -t none --cpu 65c02 -Os x80/$name.c -o out/x$name.s
    ca65 out/x$name.s -o out/x$name.o
    ld65 -C x80/x.cfg -m out/$name.map -o out/bin/$name out/xstart.o out/x$name.o out/libx80.a none.lib
done
# Une meme source pour les commandes externes de supervision.
ca65 x80/wait.s -o out/wait.o
cc65 -t none --cpu 65c02 -Os x80/monitor.c -o out/monitor.s
ca65 out/monitor.s -o out/monitor.o
ld65 -C x80/x.cfg -m out/systat.map -o out/bin/systat out/xstart.o out/monitor.o out/row.o out/wait.o out/libx80.a none.lib
cc65 -t none --cpu 65c02 -Os -D PROCESS_VIEW x80/monitor.c -o out/ps.s
ca65 out/ps.s -o out/ps.o
ld65 -C x80/x.cfg -m out/ps.map -o out/bin/ps out/xstart.o out/ps.o out/libx80.a none.lib
cc65 -t none --cpu 65c02 -Os -D SYSCTL_VIEW x80/monitor.c -o out/sysctl.s
ca65 out/sysctl.s -o out/sysctl.o
ld65 -C x80/x.cfg -m out/sysctl.map -o out/bin/sysctl out/xstart.o out/sysctl.o out/libx80.a none.lib
for app in jobs vmstat iostat top free netstat;do
    cp out/bin/systat out/bin/$app
done
cl65 -t none -C app.cfg -o out/bin/clocktest clocktest.s
ca65 x80/reset.s -o out/reset.o
cc65 -t none --cpu 65c02 -Os x80/power.c -o out/sync.s
ca65 out/sync.s -o out/sync.o
ld65 -C x80/x.cfg -o out/bin/sync out/xstart.o out/sync.o out/libx80.a none.lib
cc65 -t none --cpu 65c02 -Os -D REBOOT x80/power.c -o out/reboot.s
ca65 out/reboot.s -o out/reboot.o
ld65 -C x80/x.cfg -o out/bin/reboot out/xstart.o out/reboot.o out/reset.o out/libx80.a none.lib
cc65 -t none --cpu 65c02 -Os x80/bench.c -o out/bench.s
ca65 out/bench.s -o out/bench.o
ld65 -C x80/x.cfg -m out/benchmark.map -o out/bin/benchmark out/xstart.o out/bench.o out/libx80.a none.lib
for app in nice renice time;do cp out/bin/benchmark out/bin/$app;done
sh x80/native.sh

cc65 -I out -t none --cpu 65c02 -Os x80/cgen.c -o out/cgen.s
ca65 out/cgen.s -o out/cgen.o
ld65 -C x80/x.cfg -m out/cgen.map -o out/bin/cgen out/xstart.o out/cgen.o out/libx80.a none.lib
python3 x80/mklib.py
# Les buffers PCC et cp sont à adresse fixe. Empêcher tout chevauchement.
python3 - <<'PY'
from pathlib import Path
for name,base in [('pccx',0xa400),('pccw',0xc000),('pcc',0xbdff),('pcc1',0xbc00),('pcc16',0xbc00),('pccg16',0xc000),('pcc2',0xc000),('pcopy',0xb000)]:
    last=next(int(r.split()[2],16) for r in Path('out/'+name+'.map').read_text().splitlines() if r.startswith('BSS '))
    assert last<base,(name,hex(last))
PY
