"""Probe the object-file route to BRK32 and a budget that cannot fit."""
from pathlib import Path
import tempfile, os, sys, subprocess
sys.path.insert(0,'tools')
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace(mark,mark+r"""
    await until('cc -c kr.c','OBJECT BYTES');
    await until('ld -H 8192 -o high /lib/crt0.o kr.o -lc','');
    await until('high','KROK');
    await until('ld32 -H 32768 -o bad kr.o -lc','arena full');
    await until('cc -32 -o child child.c','OBJECT BYTES');
    await until('child','child passed');
    assert.ok(screen().includes('parent passed'),screen());
    console.log('FORK PASS',nb);
    return null;
""")
disk=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
disk.file(2,'kr.c',Path('tests/kr-current/global.c').read_bytes(),0o100644)
disk.file(2,'child.c',Path('tests/memory-current/child.c').read_bytes(),0o100644)
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (root/'boot.cjs').write_text(src)
    (root/'test.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=sys.argv[2],MB_SLOT='1',TIMER='2',INIT_TEST='1',IMAGE=str(root/'test.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=root,env=env,check=True)
