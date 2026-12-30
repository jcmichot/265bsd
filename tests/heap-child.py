"""Run native heap fork isolation checks against the distributed disk."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume

with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v = Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
    v.file(2,'child.c',Path('tests/memory-current/child.c').read_bytes(),0o100644)
    (root/'test.po').write_bytes(v.data)
    script = Path('tests/test-apple2js.cjs').read_text()
    marker = "await until('','Cards: last scan');"
    assert marker in script
    probe = """
    if(nb===64){
        await until('cc -o child child.c','OBJECT BYTES');
        fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    }
    await until('child','child passed');
    assert.ok(screen().includes('parent passed'));
    return null;
"""
    (root/'boot.cjs').write_text(script.replace(marker,marker+probe))
    for banks, image in [('64','test.po'),('1','ready.po')]:
        env = dict(os.environ, BANKS=banks, MB_SLOT='1', TIMER='2',
                   INIT_TEST='1', IMAGE=str(root/image))
        subprocess.run(['node','boot.cjs','--console'],cwd=root,env=env,check=True,timeout=240)
        print('PASS',banks,'aux banks',flush=True)
