"""Check the legacy page loader and direct AUX dispatch without a timer."""
from pathlib import Path
import tempfile, os, sys, subprocess
sys.path.insert(0, 'tools')
from installbin import Volume

def volume(filename):
    return Volume(bytearray(Path(filename).read_bytes()))

old = volume(os.environ['BASE_IMAGE'])
new = volume(os.getenv('TEST_IMAGE','265bsd-02716.po'))
new.file(2,'old',old.bytes(old.entries(10)['echo']),0o100555)
labels = Path(os.environ['AUTO_LABELS']).read_text().splitlines()
def symbol(name):
    return str(next(int(row.split()[1],16) for row in labels if row.endswith('._'+name)))

src = Path('tests/test-apple2js.cjs').read_text()
mark = "await until('','Cards: last scan');"
assert mark in src
src = src.replace(mark,mark+r"""
    const runs=()=>cpu.read(Number(process.env.RUNS));
    const moves=()=>cpu.read(Number(process.env.MOVES));
    const start=runs(), beforeMoves=moves();
    await until('echo ONE TWO | wc','1 2 8');
    assert.equal(moves(),beforeMoves);
    console.log('AUX dispatches',(runs()-start)&255);
    if(nb>3)assert.notEqual(runs(),start);
    await until('/old LEGACY','\nLEGACY\n');
    if(nb>1)assert.notEqual(moves(),beforeMoves);
    await until('fsck','FSCK OK');
    return null;
""")
with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src)
    (w/'poll.po').write_bytes(new.data)
    for n in sys.argv[2:]:
        subprocess.run(['node','boot.cjs','--console'],cwd=w,check=True,timeout=240,
            env=dict(os.environ,BANKS=n,TIMER='0',MB_SLOT='0',RUNS=symbol('bankRuns'),
                     MOVES=symbol('relocated'),IMAGE=str(w/'poll.po'),INIT_TEST='1'))
