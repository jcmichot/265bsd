"""Boot real 65C02 code in a private Apple2js instance."""
from pathlib import Path
import tempfile,sys,os,subprocess
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
probe="""
    await until('file /usr/local/bin/mbtest','RAMWorks');
    if(nb<8){
        await until('mbtest','RAMWorks required');
        assert(!screen().includes('nested modules OK'));
    }else{
        await until('mbtest','multi-bank OK');
        assert(screen().includes('bank resize and move OK'));
        console.log(screen().split('# mbtest').at(-1));
        if(nb===64)assert(screen().includes('64K boundary OK'));
        await until('mbtest depth','depth rejected');
        await until('mbtest','multi-bank OK');
    }
    await until('fsck','FSCK OK');
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=140,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(Path('265bsd-02716.po').resolve()),INIT_TEST='1'))
