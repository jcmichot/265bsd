"""Exercise V7 mapping changes and mutation with IRQs on a disposable disk."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0,'tools')
from rebuild_v7lib import Volume, read_file

deps,banks,image=sys.argv[1:]
volume=Volume(bytearray(Path(image).read_bytes()))
# Unique sector contents on both sides of the single and double indirect
# boundaries. Retain the final partial sector to check EOF handling.
pattern=bytes((i*37+(i>>8)*19+(i>>16))&255 for i in range(140*512+37))
volume.file(2,'pattern',pattern,0o100644)
volume.file(2,'patch',bytes(range(127)),0o100644)
probe=r"""
    // Release direct, single and double indirect blocks and roll the
    // 50-entry free list several times before allocating again.
    await until('rm /pattern','REMOVED');
    await until('dd if=/patch of=/new bs=127','1+0 records out');
    await until('echo ok >/new','');
    await until('fsck','FSCK OK');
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
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,env=env,check=True,timeout=600)
    after=Volume((folder/'post.po').read_bytes())
    assert 'pattern' not in after.entries(2)
    assert read_file(after,'new').strip()==b'ok'
    subprocess.run(['python3','tools/fsck.py',str(folder/'post.po')],check=True)
    print('PASS double indirect unlink and reuse')
