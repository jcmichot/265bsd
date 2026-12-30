"""Check the installed lex and yacc with pipe input on a private V7 volume.

Run python3 tests/genpipe.py DEPS AUX_BANKS IMAGE from the repository root.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, 'tools')
from installbin import Volume

deps,banks,boot=sys.argv[1:]
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
checks=r"""
    async function check(cmd,expected){
        const before=cpu.getCycles();
        await until(cmd,'');
        const lines=screen().split('\n');
        const index=lines.lastIndexOf('# '+cmd);
        assert.ok(index>=0,cmd+' missing from screen\n'+screen());
        const reply=lines.slice(index+1,-1).join('\n').trim();
        console.log(cmd,cpu.getCycles()-before,JSON.stringify(reply));
        if(expected instanceof RegExp)assert.match(reply,expected,cmd);
        else assert.equal(reply,expected,cmd);
        return reply;
    }
    await check('lex','lex: usage: lex [-t] file.l');
    await check('yacc','yacc: usage: yacc [-d] file.y');

    // Ensure an oversized stream is rejected before creating output.
    await check('cat over.l | lex','lex: input over 6144 bytes');
    await check('cat over.y | yacc -d -','yacc: input over 6144 bytes');

    // Compare named input, short stdin and a padded 6144-byte source.
    // The three-stage pipeline uses the second spool for its input.
    const count=await check('lex -t /usr/src/lang/math.l | wc -c',/^[1-9][0-9]+$/);
    await check('cat /usr/src/lang/math.l | lex -t | wc -c',count);
    await check('cat full.l | lex -t - | wc -c',count);

    // In a two-stage pipeline the spec reader uses the first spool.
    await check('cat full.l | lex -','');
    await check('cat full.y | yacc -d','');
    await check('cat y.tab.h',/^#define NUMBER 257/);
    await check('cc -o math y.tab.c',/OBJECT BYTES/);
    await check('cat /usr/src/lang/formula | math','answer 14');
    await check("echo '1+2+3' | math",'answer 6');
    await check('fsck','FSCK OK');
    console.log("PASS");
    return null;
"""

disk=Volume(bytearray(Path(boot).read_bytes()))
for ext in ('l','y'):
    spec=Path('rootfs/usr/src/lang','math.'+ext).read_bytes()
    # Padding goes before the rules so the parser needs the last sector.
    full=spec.rjust(6144,b' ')
    disk.file(2,'full.'+ext,full,0o100644)
    disk.file(2,'over.'+ext,b' '+full,0o100644)

with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(deps).resolve())
    (w/'boot.cjs').write_text(src.replace(mark,mark+checks))
    (w/'private.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',
             IMAGE=str(w/'private.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
