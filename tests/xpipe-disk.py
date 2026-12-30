"""Read a lexer specification from the last track while a wide pipe is active."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

deps, banks, image = sys.argv[1:]
source = Path('tests/disk2.cjs').read_text()
marker = "await until('','Welcome to 2.65BSD');"
assert marker in source
# Replace the drive identifier with an actual input file at block 279.
start = source.index("raw.set(Buffer.from('SLOT-")
end = source.index('await ctl.setBinary',start)
source = source[:start]+"""
            const spec=fs.readFileSync('math.l');
            raw.set(spec,279*512);
            raw[1088]=spec.length;
            """+source[end:]
source = source.replace(marker, marker+r"""
    async function check(cmd){
        await until(cmd,'');
        const lines=screen().split('\n');
        const at=lines.lastIndexOf('# '+cmd);
        assert.ok(at>=0,screen());
        const answer=lines.slice(at+1,-1).join('\n').trim();
        console.log(cmd,JSON.stringify(answer));
        return answer;
    }
    await check('mkdir /prodos');
    await check('mount -t prodos /dev/fds6d2 /prodos');
    const control=await check('lex -t /usr/src/lang/math.l | wc -c');
    assert.match(control,/^[1-9][0-9]*$/);
    assert.equal(await check('lex -t /prodos/hello | wc -c'),control);
    assert.match(await check('cat /prodos/hello'),/yylval/);
    assert.match(await check('nonexistent'),/not found/i);
    assert.match(await check('date'),/UTC/);
    await check('umount /prodos');
    assert.equal(await check('fsck'),'FSCK OK');
    console.log("PASS");
    return null;
""")
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(deps).resolve())
    (w/'boot.cjs').write_text(source)
    (w/'math.l').write_bytes(Path('rootfs/usr/src/lang/math.l').read_bytes())
    env=dict(os.environ, BANKS=banks, TIMER='2', FDS='6', FLOPPY140='1',
             IMAGE=str(Path(image).resolve()))
    subprocess.run([sys.executable,Path('tests/prodos.py').resolve()],cwd=w,env=env,check=True)
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
