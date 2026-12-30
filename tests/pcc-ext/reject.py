"""Verify guest diagnostics and scratch cleanup on isolated V7 disks."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume

def source(name):
    return Path('tests/pcc-ext',name+'.c').read_text()

cases=[
    ('int abcdefghijklmnopqrstuvwxyz123456;','identifier >31'),
    ('main(){char bytes[8193];return 0;}','software frame'),
    (source('aliases').replace('main()', 'typedef int extra;\nmain()'),'aliases'),
    (source('constants').replace('C511}', 'C511,extra}'),'aliases'),
    (source('records').replace('int a,b,','int z,a,b,',1),'fields'),
    (source('records').replace('struct R0 a;', 'struct extra {int i;};\nstruct R0 a;'),'struct tag'),
    ('struct Large { char x[32768];char y;};main(){return 0;}','record size')
]
js=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in js
js=js.replace('300000:80000','9000000:80000').replace(mark,mark+"""
    for(const [i,msg] of process.env.REJECT.split(',').entries()){
        await until('cc -S err'+i+'.c','pcc: '+msg);
    }
    await until('fsck','FSCK OK');
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    return null;
""")
disk=Volume(bytearray(Path('265bsd-02734.po').read_bytes()))
for i,(text,_) in enumerate(cases):
    disk.file(2,'err%d.c'%i,text.encode(),0o100644)
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (root/'boot.cjs').write_text(js)
    (root/'before.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',INIT_TEST='1',
             IMAGE=str(root/'before.po'),REJECT=','.join(msg for _,msg in cases))
    subprocess.run(['node','boot.cjs','--console'],cwd=root,env=env,check=True)
    after=Volume(bytearray((root/'post.po').read_bytes()))
    assert not {'.pcctab','.pcctxt','.pcc.sym'}.intersection(after.entries(2))
    print('PASS',len(cases),'diagnostics, AUX banks',sys.argv[2])
