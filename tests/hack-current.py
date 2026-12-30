"""Boot the distributed disk twice, using stock RAM and RAMWorks."""
from pathlib import Path
import tempfile,sys,os,subprocess

source = Path('tests/test-apple2js.cjs').read_text()
mark = "await until('','Cards: last scan');"
probe = r"""
    if(nb===1){
        await until('hack','Hack needs 4 MiB');
    }else{
        await until('hack -F\r  i   S','Be seeing you');
        assert.ok(frames.some(s=>s.includes('welcome to hack!')));
        assert.ok(frames.some(s=>s.includes('sword')));
        frames.length=0;
        await until('hack\r   Qy   ','Goodbye Fighter');
        assert.ok(frames.some(s=>s.includes('Really quit?')));
        await until('hack -s','player');
        console.log(screen());
    }
    await until('fsck','FSCK OK');
    return;
"""
assert mark in source and 'keys.shift(); reads=0;' in source
source = source.replace(mark,mark+probe,1).replace('const seen=new Set();',
    'const frames=[]; const seen=new Set();').replace('keys.shift(); reads=0;',
    'if(keys.length)frames.push(screen()); keys.shift(); reads=0;')
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(source)
    for banks in ('1','64'):
        subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=420,
            env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',
                     IMAGE=str(Path('265bsd-02739.po').resolve()),INIT_TEST='1'))
