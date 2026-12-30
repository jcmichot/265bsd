"""Append beyond the last double-indirect V7 sector and read both sides."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
sys.path.insert(0,'tools')
from rebuild_v7lib import Volume, read_file

deps,banks,image=sys.argv[1:]
volume=Volume(bytearray(Path(image).read_bytes()))
last=bytes(range(256))*2
suffix=b'FIRST TRIPLE BLOCK'
volume.file(2,'limit',bytes(16521*512)+last,0o100644)
volume.file(2,'suffix',suffix,0o100644)
probe=r"""
    await until('dd if=/suffix of=/limit bs=512 seek=16522','0+1 records out');
    await until('dd if=/limit of=/result bs=512 skip=16521','1+1 records out');
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
script=Path('tests/test-apple2js.cjs').read_text()
boot="else await until('','Cards: last scan');"
assert script.count(boot)==1
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(deps).resolve())
    (folder/'boot.cjs').write_text(script.replace(boot,boot+probe))
    (folder/'private.po').write_bytes(volume.data)
    env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE=str(folder/'private.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,env=env,check=True,timeout=300)
    after=Volume((folder/'post.po').read_bytes())
    assert read_file(after,'result')==last+suffix
    subprocess.run([sys.executable,'tools/fsck.py',str(folder/'post.po')],check=True)
    print('PASS triple indirection')
