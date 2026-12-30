"""Cross-build a temporary X80 command, install only on a private disk."""
from pathlib import Path
import tempfile,subprocess,sys,os
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
deps,nb,boot=sys.argv[1:]
script=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in script
script=script.replace(mark,mark+"""
    await until('arenacheck','ARENA PASS');
    const pages=Math.min(15,Number(nb)-1)*16;
    assert.ok(screen().includes('RAM PAGES '+pages+'\\n'),screen());
    console.log(nb,pages,'RAM pages');
    await until('fsck','FSCK OK');
    return null;
""",1)
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(deps).resolve())
    (w/'boot.cjs').write_text(script)
    objects=[]
    for src in ['x80/start.s','x80/lib.c','tests/arena-check.c']:
        local=w/Path(src).name
        local.write_bytes(Path(src).read_bytes())
        obj=local.with_suffix('.o')
        subprocess.run(['cl65','-t','none','--cpu','65c02','-Os','-I','x80',
                        '-D','BSD65_SOURCE_TREE','-c','-o',obj,local],check=True)
        objects.append(obj)
    subprocess.run(['ld65','-C','x80/x.cfg','-o',w/'app',*objects,'none.lib'],check=True)
    disk=Volume(bytearray(Path(boot).read_bytes()))
    disk.file(10,'arenacheck',image((w/'app').read_bytes(),4),0o101555)
    (w/'disk.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=nb,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE=str(w/'disk.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
