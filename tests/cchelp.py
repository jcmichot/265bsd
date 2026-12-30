"""Check both driver names on a private Apple2js volume."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

HELP = r"""
    let helpReference;
    for(const cmd of ['cc -help','pcc -help','/bin/cc -help','/bin/pcc -help']){
        await until(cmd,'');
        const result=screen().split('# '+cmd+'\n').at(-1).split('\n# _')[0].trim();
        if(!helpReference) console.log(result);
        assert.ok(result.includes('cc | pcc') && result.includes('-ansi') &&
                  result.includes('-O0') && result.includes('-lcurses'),cmd);
        if(helpReference) assert.strictEqual(result,helpReference);
        helpReference=result;
        await until('echo $?','');
        assert.ok(screen().split('# echo $?\n').at(-1).trim().startsWith('0'));
        console.log(cmd,'OK');
    }
    return null;
"""
def main():
    deps, banks, filename = sys.argv[1:]
    source = Path("tests/test-apple2js.cjs").read_text()
    boot = "await until('','Cards: last scan');"
    assert boot in source
    source = source.replace("300000:80000", "9000000:80000")
    source = source.replace(boot, boot + HELP, 1)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder/"deps").symlink_to(Path(deps).resolve())
        (folder/"boot.cjs").write_text(source)
        (folder/"private.po").write_bytes(Path(filename).read_bytes())
        env = dict(os.environ, BANKS=banks, TIMER="2", MB_SLOT="1", INIT_TEST="1",
                   IMAGE=str(folder/"private.po"))
        subprocess.run(["node", "boot.cjs", "--console"], cwd=folder, env=env,
                       check=True, timeout=600)


if __name__ == "__main__":
    main()
