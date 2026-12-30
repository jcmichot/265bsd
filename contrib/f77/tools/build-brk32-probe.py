#!/usr/bin/env python3
"""Build a fair *partial* compiler benchmark: lex and parser as BRK32.
Other passes still use X80 page allocators and are deliberately excluded.
The tools are built in a separate directory for the ABI probe only.
"""
import argparse,struct,subprocess
from pathlib import Path
src=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
p.add_argument('bsd',type=Path);p.add_argument('out',type=Path)
p.add_argument('--overlay',action='store_true')
p.add_argument('--fast-io',action='store_true')
a=p.parse_args()
bsd=a.bsd.resolve();out=a.out.resolve()
assert bsd!=out and bsd not in out.parents
out.mkdir(parents=True,exist_ok=False)
b=bsd/'bin-src'
cfg=(b/'user.cfg').read_text().replace('start=$8000,size=$1B80','start=$0800,size=$8000')
def run(*args):subprocess.run(list(map(str,args)),check=True)
def obj(path,name):
    f=out/(name+'.o')
    if path.suffix=='.c':
        s=out/(name+'.s')
        flags=['-D','F77_BRK32']+(['-D','F77_OVERLAY'] if a.overlay else [])+(['-D','F77_BRKSTREAM'] if a.fast_io else [])
        run('cc65','-t','none','--cpu','65c02','-Os',*flags,
            '-I',src/'src','-I',b/'brk32','-I',b/'mp','-I',b,path,'-o',s)
        path=s
    run('ca65',path,'-o',f);return f
common=[obj(b/'brk32/start.s','start'),obj(src/'src/brkentry.c','entry'),
        obj(b/'brk32/process.c','process'),obj(b/'brk32/heap.c','heap')]
cards=obj(src/'src/cards.c','cards')
for name in ('lex','parse'):
    n='f77'+name
    pieces=common+[obj(src/'src'/(name+'pass.c'),n)]
    if name=='lex':pieces.append(cards)
    raw=out/(n+'.raw');config=out/(n+'.cfg');layout=out/(n+'.map')
    window=out/(n+'.ov0')
    recipe=cfg
    if a.overlay:
        recipe=recipe.replace('MEMORY {',f'MEMORY {{\n W0: file="{window}",start=$A000,size=$2000,fill=yes;')
        recipe=recipe.replace('SEGMENTS {','SEGMENTS {\n OV0: load=W0,type=ro;')
    config.write_text(recipe)
    run('ld65','-C',config,'-m',layout,'-o',raw,*pieces,'none.lib')
    data=raw.read_bytes();chunks=(len(data)+2047)//2048
    end=int(next(r.split()[2] for r in layout.read_text().splitlines() if r.startswith('BSS ')),16)
    assert end<0x8800 and chunks<=16
    run('ca65','-D',f'CHUNKS={chunks}','-D',f'OVERLAYS={int(a.overlay)}',b/'brk32/super.s','-o',out/'super.o')
    run('ld65','-t','none','-o',out/'super',out/'super.o')
    supercode=(out/'super').read_bytes();assert len(supercode)==4096 and supercode[8:12]==b'BR32'
    payload=data.ljust(chunks*2048,b'\0')
    if a.overlay:
        assert window.stat().st_size==8192 and any(window.read_bytes())
        payload+=window.read_bytes()
    (out/n).write_bytes(struct.pack('<8H',0o407,4096,0,512,len(payload)>>16,0x8000,len(payload)&65535,1025)+supercode+payload)
    print(n,len(data),'resident bytes, BSS end',hex(end),'overlay',a.overlay)
