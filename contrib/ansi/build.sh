#!/bin/sh
# Run in the main build root. Keep the ANSI and K&R versions of the
# identically named frontends, headers and generators strictly separate.
set -eu
dest=out/ansi
mkdir -p "$dest/x80" "$dest/bash"
cp -R ports/ansi/pcc65 "$dest/"
cp x80/lib.c x80/lib.h x80/abi.h x80/start.s x80/x.cfg x80/fastalloc.h x80/faralloc.h "$dest/x80/"
cp ports/ansi/x80/* "$dest/x80/"
cp bash/frame.h "$dest/bash/"
cp aout.h sys.h monitor.h msg.h clock.h outline.py aout.py "$dest/"
cd "$dest"
# Outline repeated code independently for each generator page.
python3 - <<'PYOUT'
from pathlib import Path
p=Path("outline.py")
s=p.read_text().replace('for segment in ("CODE",','for segment in ("GENA","GENA","GENB","GENB","GENC","GENC","STACKCODE","CODE","CODE","CODE",')
p.write_text(s)
PYOUT
mkdir -p out/bin result
# Encode common reduction actions in two bits (three values plus a
# fallback to the authoritative disk table). Generated, never hand edited.
python3 - <<'PYFAST'
from pathlib import Path
import struct
data=Path("pcc65/pcc.tbl").read_bytes()
words=struct.unpack("<%dh"%(len(data)//2),data)
offset=int(next(line.split()[2] for line in Path("pcc65/grammar.h").read_text().splitlines() if line.startswith("#define YYACTIONS ")))
actions=words[offset:offset+256]
common={0:0,0x1001:1,0x2130:2}
packed=[sum(common.get(actions[i+j],3)<<(2*j) for j in range(4)) for i in range(0,256,4)]
Path("pcc65/action-fast.h").write_text("static const u8 fastActions[]={"+",".join(map(str,packed))+"};\n")
PYFAST
python3 pcc65/crossdecl.py
cp pcc65/action-fast.h out/cross/pcc65/
printf '#include "../../../x80/fastalloc.h"\n' >out/cross/x80/fastalloc.h
printf '#include "../../../x80/faralloc.h"\n' >out/cross/x80/faralloc.h
ca65 x80/start.s -o out/xstart.o
ca65 x80/pcaescape.s -o out/pcaescape.o
ca65 x80/pcaliteral.s -o out/pcaliteral.o
cc65 -t none --cpu 65c02 -Os x80/lib.c -o out/xlib.s
ca65 out/xlib.s -o out/xlib.o
ar65 a out/libx80.a out/xlib.o out/pcaescape.o out/pcaliteral.o
for name in pcc pcc1 pcc16 pccg16 pccpack pcc2 pccw pccx pcctypes pccrec pccframe; do
    echo "$name"
    cc65 -t none --cpu 65c02 -Os "out/cross/x80/$name.c" -o "out/x$name.s"
    case "$name" in pcc|pcc1|pcc16|pcctypes|pccrec|pccframe|pcc2|pccg16|pccw) python3 outline.py "out/x$name.s";; esac
    ca65 "out/x$name.s" -o "out/$name.o"
    cfg=x80/x.cfg
    case "$name" in pcc2|pccg16) cfg=x80/pccgen.cfg;; pcc16) cfg=x80/pccparse.cfg;; esac
    ld65 -C "$cfg" -m "out/$name.map" -o "out/bin/$name" out/xstart.o "out/$name.o" out/libx80.a none.lib
    case "$name" in pcc16) cp out/stack-page result/pcastack.raw;; pcc2|pccg16)
        cp out/page-a "result/${name}a.raw"
        cp out/page-b "result/${name}b.raw"
        cp out/page-c "result/${name}c.raw";;
    esac
done
# Bank reservation pass uses the unmodified faralloc.h from the reference.
cc65 -t none --cpu 65c02 -Os x80/pcasig.c -o out/xpcasig.s
ca65 out/xpcasig.s -o out/pcasig.o
ld65 -C x80/x.cfg -m out/pcasig.map -o out/bin/pcasig out/xstart.o out/pcasig.o out/libx80.a none.lib
python3 - <<'PY'
from pathlib import Path
from aout import image
limits={'pcc':0xbdff,'pccx':0xa400,'pcc2':0xb360,'pccg16':0xb360}
for path in Path('out/bin').iterdir():
    name=path.name
    m=Path('out/'+name+'.map')
    end=next(int(s.split()[2],16) for s in m.read_text().splitlines() if s.startswith('BSS '))
    print(name,hex(end),hex(limits.get(name,0xc000)),flush=True)
    if end>=limits.get(name,0xc000): raise SystemExit(name+' overlaps fixed window')
    Path('result/'+name+'.aout').write_bytes(image(path.read_bytes(),4))
    Path('result/'+name+'.map').write_bytes(m.read_bytes())
PY
python3 - <<'PYPACK'
from pathlib import Path
import struct
data=Path("pcc65/pcc.tbl").read_bytes()
words=list(struct.unpack("<%dh"%(len(data)//2),data))
header=Path("pcc65/grammar.h").read_text()
defines={line.split()[1]:int(line.split()[2]) for line in header.splitlines() if line.startswith("#define ")}
limit=defines["YYTABLELEN"]
assert 2*limit<=defines["YYSTATES"]
native=words[:]
for i in range(limit):
    native[2*i]=words[defines["YYTABLE"]+i]
    native[2*i+1]=words[defines["YYCHECK"]+i]
Path("result/pcc.tbl").write_bytes(struct.pack("<%dh"%len(native),*native))
PYPACK
