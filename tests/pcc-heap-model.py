"""Compile a heap/fork probe in the guest and verify the actual linked ABI."""
from pathlib import Path
import tempfile, os, sys, subprocess, struct
sys.path.insert(0,'tools')
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace(mark,mark+r"""
    await until('cc -o child child.c','OBJECT BYTES');
    await until('child','child passed');
    assert.ok(screen().includes('parent passed'),screen());
    await until('fsck','FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
""")
disk=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
disk.file(2,'child.c',Path('tests/memory-current/child.c').read_bytes(),0o100644)
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (root/'boot.cjs').write_text(src)
    (root/'test.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=sys.argv[2],MB_SLOT='1',TIMER='2',INIT_TEST='1',IMAGE=str(root/'test.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=root,env=env,check=True)
    ready=Volume(bytearray((root/'ready.po').read_bytes()))
    h=struct.unpack_from('<8H',ready.bytes(ready.entries(2)['child']))
    assert h[0]==0o407 and h[7]==1 and h[3]==0,h
    print('HEAP PASS',h)
