"""Recompile the initializer module with all eight native programs installed."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    script = Path('tests/test-apple2js.cjs').read_text()
    marker = "await until('','Cards: last scan');"
    assert marker in script
    probe = """
    await until('cc -c /usr/src/pcc/init.c','OBJECT BYTES 4094');
    await until('fsck','FSCK OK');
    console.log('NATIVE INIT PASS');
    return null;
    """
    # Accelerate only the masked two-page copy in this long compiler test.
    script = script.replace('cpu.step();',Path('tests/fastcopy-current.js').read_text())
    (root/'boot.cjs').write_text(script.replace(marker,marker+"if(true){"+probe+"}"))
    (root/'test.po').write_bytes(Path(sys.argv[2] if len(sys.argv)>2 else '265bsd-02716.po').read_bytes())
    subprocess.run(['node','boot.cjs','--console'],cwd=root,check=True,
        env=dict(os.environ,BANKS='64',MB_SLOT='1',TIMER='2',INIT_TEST='1',IMAGE=str(root/'test.po')))
