"""Measure native PCC with a private boot volume, on an emulated 65C02."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace('300000:80000','9000000:80000').replace(mark,mark+r"""
    for(const cmd of ['cc -S t.c','as -o t.o t.s','ld -o classic /lib/crt0.o t.o -lc','classic','ld32 -o wide /lib/crt0.o t.o -lc','wide','cc -o check t.c','check','fsck']){
        const start=cpu.getCycles();
        await until(cmd,'');
        const out=screen().split('# '+cmd+'\n').at(-1).trim();
        console.log(nb,cmd,cpu.getCycles()-start,out);
        if(['classic','wide','check'].includes(cmd))assert.ok(out.includes('KROK'));
        if(cmd=='fsck')assert.ok(out.includes('FSCK OK'));
    }
    return null;
""")
disk=Volume(bytearray(Path(sys.argv[3]).read_bytes()))
disk.file(2,'t.c',b'main(){puts("KROK");return 0;}\n',0o100644)
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src)
    (w/'private.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',INIT_TEST='1',
             IMAGE=str(w/'private.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
