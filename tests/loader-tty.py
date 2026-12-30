"""Test BRK32 mailbox boundaries, console cancellation and redirected output."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, 'tools')
from installbin import Volume

v = Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
v.file(2, 'longio.c', b'''char text[259];
main(){
    int i;
    for(i=0;i<258;i++) text[i]='A'+(i&7);
    puts80("ok");
    puts80(text);
    return 0;
}
''', 0o100644)
v.file(2, 'spin.c', b'''main(){
    int i;
    i=0;
    while(1)i=i+1;
    return 0;
}
''', 0o100644)
src = Path('tests/test-apple2js.cjs').read_text()
mark = "await until('','Cards: last scan');"
assert mark in src
src = src.replace('function step(){', '''
    let interrupt=false, since=-1;
    function step(){
        if(interrupt && mmu.auxread && cpu.getPC()>=0x800 && cpu.getPC()<0x8800){
            if(since<0)since=cpu.getCycles();
            // The first timer slice must have had a chance to expire.
            if(cpu.getCycles()-since>550000){
                keys.push(3);
                interrupt=false;
            }
        }
''').replace(mark,mark+r"""
    await until('cc -32 -o longio longio.c','OBJECT BYTES');
    await until('cc -32 -o spin spin.c','OBJECT BYTES');
    await until('longio','ABCDEFGH');
    await until('longio > /saved','');
    await until('longio | wc','2 2 262');
    interrupt=true;
    await until('spin','');
    assert.equal(interrupt,false);
    await until('echo $?','\n130\n');
    await until('longio | wc','2 2 262');
    await until('sysctl kern.textcheck','kern.textcheck: 0');
    await until('fsck','FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
""")
with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src)
    (w/'test.po').write_bytes(v.data)
    env = dict(os.environ,BANKS=sys.argv[2],MB_SLOT='1',TIMER='2',
               INIT_TEST='1',IMAGE=str(w/'test.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True,timeout=420)
    ready = Volume(bytearray((w/'ready.po').read_bytes()))
    data = ready.bytes(ready.entries(2)['saved'])
    assert data == b'ok\n' + b'ABCDEFGH'*32 + b'AB\n', data
    print('PASS BRK32 tty',sys.argv[2])
