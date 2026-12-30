"""Check cache key and invalidation on a private volume."""
from pathlib import Path
import tempfile, os, sys, subprocess
sys.path.insert(0,'tools')
from installbin import Volume
deps, image = sys.argv[1:]
harness = Path('tests/test-apple2js.cjs').read_text()
marker = "    if(quick==='readonly'||quick==='discard'||process.env.PHASOR_MODE)await until"
assert marker in harness
probe = r"""
    await until('','Welcome to 2.65BSD');
    // Make both parent directories contain the same 14-byte key.
    await until('cd /home','');
    await until('mkdir a','');
    await until('mkdir b','');
    await until('echo FIRST >a/abcdefghijklm1','');
    await until('echo OTHER >a/abcdefghijklm2','');
    await until('echo THIRD >b/abcdefghijklm1','');
    await until('cat a/abcdefghijklm1','FIRST');
    await until('cat a/abcdefghijklm2','OTHER');
    await until('cat b/abcdefghijklm1','THIRD');
    await until('cat a/abcdefghijklm1','FIRST');
    await until('rm a/abcdefghijklm1','REMOVED');
    await until('echo REUSED >a/new','');
    await until('cat a/abcdefghijklm1','NO FILE');
    await until('ln a/new a/abcdefghijklm1','');
    await until('cat a/abcdefghijklm1','REUSED');
    await until('rm a/new','REMOVED');
    await until('cat a/abcdefghijklm1','REUSED');
    await until('cat a/../b/abcdefghijklm1','THIRD');
    await until('cat a/abcdefghijklm12','NO FILE');
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    return;
"""
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    (tmp/'deps').symlink_to(Path(deps).resolve())
    (tmp/'boot.cjs').write_text(harness.replace(marker,probe+marker))
    subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,
        env=dict(os.environ,BANKS='1',TIMER='0',MB_SLOT='0',INIT_TEST='1',
                 IMAGE=str(Path(image).resolve())))
    path=tmp/'post.po'
    v=Volume(path.read_bytes())
    folder=v.entries(v.entries(14)['a'])
    assert 'new' not in folder
    assert v.bytes(folder['abcdefghijklm1']).strip()==b'REUSED'
    assert v.bytes(folder['abcdefghijklm2']).strip()==b'OTHER'
    subprocess.run(['python3','tools/fsck.py',str(path)],check=True)
    print('PASS key length, parent identity, invalidation and inode reuse')
