"""Time fixed-address commands on private copies of both images."""
import os, shutil, subprocess, sys, tempfile
from pathlib import Path

src = Path('tests/test-apple2js.cjs').read_text()
mark = "await until('','Cards: last scan');"
assert mark in src
src = src.replace(mark, mark + r"""
    for(const [cmd, reply] of [['/bin/echo HELLO','HELLO'],
                              ['/bin/basename /foo/name','name'],
                              ['/bin/expr 42 + 7','49']]){
        const before = cpu.getCycles();
        await until(cmd,'\n'+reply+'\n');
        console.log('CLASSIC',process.env.MODE,nb,cmd,cpu.getCycles()-before);
    }
    return null;
""")
with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src)
    for n in sys.argv[2:]:
        for mode, disk in [('base',os.environ['BASE_IMAGE']),('auto',os.getenv('TEST_IMAGE','265bsd-02716.po'))]:
            shutil.copyfile(disk,w/'private.po')
            subprocess.run(['node','boot.cjs','--console'],cwd=w,check=True,timeout=240,
                env=dict(os.environ,BANKS=n,TIMER='2',MB_SLOT='1',MODE=mode,
                         IMAGE=str(w/'private.po'),INIT_TEST='1'))
