#!/usr/bin/env python3
"""Build all Fortran passes as foreground X80 commands, outside BSD."""
from pathlib import Path
import subprocess,sys,shutil
src=Path(__file__).resolve().parents[1]
bsd,out=map(lambda p:Path(p).resolve(),sys.argv[1:])
assert out!=bsd and bsd not in out.parents
for tool in ('cc65','ca65','ld65'):
    if not shutil.which(tool):
        raise SystemExit("Required native build tool not found: "+tool)
out.mkdir(parents=True,exist_ok=False)
def run(*a): subprocess.run(list(map(str,a)),check=True)
def obj(name,path,*flags):
    f=out/(name+'.o')
    if path.suffix=='.c':
        code=out/(name+'.s')
        run('cc65','-t','none','--cpu','65c02','-Os','-D','BSD65_SOURCE_TREE','-D','F77_X80','-I',bsd/'x80',*flags,path,'-o',code)
        path=code
    run('ca65',path,'-o',f)
    return f
common=[obj('xstart',bsd/'x80/start.s'),obj('xlib',bsd/'x80/lib.c')]
cards=obj('cards',src/'src/cards.c')
sys.path.insert(0,str(bsd/'tools'))
from aout import image
for name,source in [('f77skip','skippass'),('f77lex','lexpass'),('f77io','iopass'),('f77rel','relpass'),('f77cargs','cargpass'),('f77type','typepass'),('f77index','indexpass'),('f77complex','complexpass'),('f77ctl','ctlpass'),('f77share','sharepass'),('f77bound','boundpass'),('f77decl','declpass'),('f77math','mathpass'),('f77parse','parsepass'),('f77sem','sempass'),('f77gen','genpass'),('f77static','staticpass'),('f77','driver')]:
    flags=['-D','F77_FAR'] if name in ('f77sem','f77decl','f77share','f77bound','f77static','f77rel','f77cargs','f77type','f77index','f77complex') else []
    # Give larger aligned buffers only to passes with measured BSS margin.
    wide=name in ('f77share','f77decl','f77sem','f77complex','f77type','f77cargs','f77gen')
    if wide or name in ('f77bound','f77static','f77index'):
        flags += ['-D','PASS_BUFFER=512','-D','F77_REUSE_BLOCK']
    elif name=='f77rel':
        flags += ['-D','PASS_BUFFER=128']
    objects=common+[obj(name,src/'src'/(source+'.c'),*flags)]
    if name=='f77lex':objects.append(cards)
    raw=out/(name+'.raw')
    layout=out/(name+'.map')
    run('ld65','-C',bsd/('x80/x20.cfg' if wide else 'x80/x.cfg'),'-m',layout,'-o',raw,*objects,'none.lib')
    end=int(next(r.split()[2] for r in layout.read_text().splitlines() if r.startswith('BSS ')),16)
    free=0xbfff-end
    assert free>= (576 if name=='f77sem' else 512 if name=='f77decl' else 512 if name in ('f77share','f77bound','f77static','f77rel','f77cargs','f77type','f77index','f77complex') else 6408 if name=='f77parse' else 256 if name=='f77gen' else 0),(name,free)
    (out/name).write_bytes(image(raw.read_bytes(),4,entry=0x7000 if wide else 0x8000))
    print(name,'X80',len(raw.read_bytes())+16,'bytes, free',free,flush=True)

# Custom foreground linker: same object reader/relocations, special output.
linksrc=out/'f77ovld.c'
linksrc.write_text((bsd/'x80/ld.c').read_text().replace('#include "ld32.inc"','#include "f77ovlink.inc"'))
item=obj('f77ovld',linksrc,'-D','PCC32','-I',src/'src')
raw=out/'f77ovld.raw'
run('ld65','-C',bsd/'x80/x.cfg','-m',out/'f77ovld.map','-o',raw,*common,item,'none.lib')
(out/'f77ovld').write_bytes(image(raw.read_bytes(),4))
brk=bsd/'bin-src/brk32'
run('ca65','-D','CHUNKS=1','-D','OVERLAYS=1',brk/'super.s','-o',out/'f77super.o')
run('ld65','-t','none','-o',out/'f77super',out/'f77super.o')
assert (out/'f77super').stat().st_size==4096
# Keep the reference ABI and patch offsets, add a checked resident load.
boot=(brk/'pccstart.s').read_text()
boot=boot.replace('start:\n','''start:
        stz $9f04
        stz $9f05
        brk
        .byte 81
        cmp #0
        beq mapped
        lda #126
        jmp _leave
mapped:
''',1)
(out/'f77boot.s').write_text(boot)
cfg=(bsd/'bin-src/user.cfg').read_text().replace('$8000,size=$1B80','$0800,size=$800').replace('$20,size=$40','$40,size=$20')
(out/'f77boot.cfg').write_text(cfg)
run('ca65',out/'f77boot.s','-o',out/'f77boot.o')
run('ld65','-C',out/'f77boot.cfg','-o',out/'f77boot',out/'f77boot.o','none.lib')
data=(out/'f77boot').read_bytes()
assert len(data)<=2048
(out/'f77boot').write_bytes(data.ljust(2048,b'\0'))
print('f77ovld X80, overlay runtime 4096+2048 bytes',flush=True)
