"""Generate 257 modules. Exercise adaptive caching and cross-pack calls."""
from pathlib import Path
import tempfile,subprocess,sys,os
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    (tmp/'deps').symlink_to(Path(sys.argv[1]).resolve())
    src=tmp/'many.c'
    src.write_text('''#include "lib.h"
#include "mb.h"
static unsigned visits;
static unsigned last(unsigned arg);
#pragma code-name(push,"MB0")
static unsigned first(unsigned arg){
    unsigned v;
    visits++;
    v=mbcall(256,last,arg);
    visits++;
    return v+4;
}
#pragma code-name(pop)
#pragma code-name(push,"MB256")
static unsigned last(unsigned arg){
    visits++;
    return arg+3;
}
#pragma code-name(pop)
int mbmain(int ac,char **av){
    if(mbcall(0,first,10)!=17 || visits!=3 || mberror())return 1;
    puts80("module 256 and return OK");
    return 0;
}
''')
    units=[]
    for start in range(1,256,64):
        asm=tmp/f'padding{start}.s'
        asm.write_text(''.join(f'.segment "MB{i}"\n.word {i}\n' for i in range(start,min(256,start+64))))
        units.append(asm)
    prog=tmp/'many'
    subprocess.run([sys.executable,'x80/multi/mbuild.py','--modules','257',
        '--data-kib','4','-o',prog,src,*units],check=True)
    subprocess.run([sys.executable,'x80/multi/install.py','265bsd-02716.po',prog,tmp/'installed.po'],check=True)
    disk=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
    root=disk.entries(2)
    disk.file(root['bin'],'many',prog.read_bytes(),0o101555)
    packs=sorted(tmp.glob('mb??????????'))
    assert len(packs)==33
    marker="await until('','Cards: last scan');"
    js=Path('tests/test-apple2js.cjs').read_text()
    assert marker in js
    for i,pack in enumerate(packs):
        if i<32:
            disk.file(root['lib'],pack.name,pack.read_bytes(),0o100444)
            continue
        for expected in ['invalid module pack','module 256 and return OK']:
            if expected.startswith('module'):
                disk=Volume(bytearray((tmp/'installed.po').read_bytes()))
            script=js.replace(marker, marker+"\nawait until('many','"+expected+"');\nawait until('fsck','FSCK OK');return null;")
            (tmp/'boot.cjs').write_text(script)
            (tmp/'test.po').write_bytes(disk.data)
            subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,timeout=140,
                env=dict(os.environ,BANKS='8',TIMER='2',MB_SLOT='1',
                         IMAGE=str(tmp/'test.po'),INIT_TEST='1'))
            if expected.startswith('invalid'):
                disk.file(root['lib'],pack.name,pack.read_bytes(),0o100444)
