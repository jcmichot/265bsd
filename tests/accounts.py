"""Private Apple2js boot and native libc tests. No edits to the source disk."""
from pathlib import Path
import tempfile, sys, os, subprocess
sys.path.insert(0,'tools')
from installbin import Volume
image = Volume(bytearray(Path(sys.argv[2]).read_bytes()))
image.file(2,'users.c',Path('tests/accounts.c').read_bytes(),0o100644)
runner=Path('tests/test-apple2js.cjs').read_text()
mark="else await until('','Cards: last scan');"
probe=r"""
    console.log(screen());
    async function check(command,token) {
        await until(command,'');
        const result=screen().split('# '+command+'\n').at(-1);
        console.log(command, result);
        assert.ok(result.includes(token) && !/FAIL|ld:|pcc:|cc:/.test(result));
    }
    await check('cc -'+(process.env.DIALECT||'kr')+' -c users.c','OBJECT BYTES');
    for (const [command,target] of [['ld -X -o userx /lib/crtx80.o users.o /lib/libcx.a','userx'],
        ['ld /lib/crt0.o users.o -lc -o classic','classic'],
        ['ld32 /lib/crt0.o users.o -lc -o aux','aux']]) {
        await check(command,'# _');
        await check(target,'ACCOUNTS PASS');
    }
    await until('fsck','FSCK OK');
    return null;
"""
runner=runner.replace(mark,mark+probe)
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    (tmp/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (tmp/'boot.cjs').write_text(runner)
    (tmp/'private.po').write_bytes(image.data)
    subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,
        env=dict(os.environ,BANKS=sys.argv[3],TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(tmp/'private.po')))
