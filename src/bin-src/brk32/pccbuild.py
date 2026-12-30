"""Install generic runtime components, never a prelinked application."""
from pathlib import Path
from subprocess import run

src = Path('bin-src/brk32')
out = Path('out')
def build(*cmd):
    run(cmd,check=True)
cfg = Path('bin-src/user.cfg').read_text().replace('$8000,size=$1B80','$0800,size=$8000')
cfg = cfg.replace('$20,size=$40','$40,size=$20')
(out/'pcc32.cfg').write_text(cfg)
for name,opts in [('pccboot',[]),('pccheap',['-D','HEAP'])]:
    build('ca65',*opts,src/'pccstart.s','-o',out/'pccboot.o')
    args=[]
    if opts:
        build('cl65','-t','none','--cpu','65c02','-Os','-c','-o',out/'heap32.o',src/'heap.c')
        args=[out/'heap32.o']
    build('ld65','-C',out/'pcc32.cfg','-m',out/'pcc32.map','-o',out/name,out/'pccboot.o',*args,'none.lib')
    raw=(out/name).read_bytes()
    end=max([len(raw)]+[int(r.split()[2],16)+1-0x800 for r in (out/'pcc32.map').read_text().splitlines() if r.startswith('BSS ')])
    (out/name).write_bytes(raw.ljust((end+511)&~511,b'\0'))
# Keep the ordinary supervisor free of overlay swap and clearing costs.
for name,overlays in [('pccsuper',0),('pccovsuper',1)]:
    build('ca65','-D','CHUNKS=0','-D',f'OVERLAYS={overlays}','-D','PCC32',
          src/'super.s','-o',out/(name+'.o'))
    build('ld65','-t','none','-o',out/name,out/(name+'.o'))
    assert (out/name).stat().st_size==4096
