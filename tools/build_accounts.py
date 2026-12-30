"""Generate relocatable PCC members using the native compiler on 0.27.29."""
from pathlib import Path
import tempfile, os, sys, subprocess
from installbin import Volume
from rebuild_v7lib import read_file

root = Path(__file__).resolve().parents[1]
src = root/'pcc65/accounts'
disk = Volume(bytearray(Path(sys.argv[2]).read_bytes()))
unit = sys.argv[3]
disk.file(2,unit+'.c',(src/(unit+'.c')).read_bytes(),0o100644)
runner = (root/'tests/test-apple2js.cjs').read_text()
mark = "else await until('','Cards: last scan');"
probe = """
    const flags=process.env.UNIT==='acct'?'-O ':'';
    await until('cc -kr '+flags+'-c '+process.env.UNIT+'.c','');
    console.log(screen());
    assert.match(screen(),/OBJECT BYTES/);
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    tmp = Path(work)
    (tmp/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (tmp/'boot.cjs').write_text(runner.replace(mark,mark+probe))
    (tmp/'input.po').write_bytes(disk.data)
    subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,
        env=dict(os.environ,BANKS='31',TIMER='0',MB_SLOT='0',INIT_TEST='1',
                 IMAGE=str(tmp/'input.po'),UNIT=unit))
    obj = read_file(Volume((tmp/'post.po').read_bytes()),unit+'.o')
    (src/(unit+'.obj')).write_bytes(obj)
