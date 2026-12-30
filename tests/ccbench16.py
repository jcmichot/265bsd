"""Measure native K&R cc and run the compiled programs in Apple2js.

Run from the source root: python3 tests/ccbench16.py DEPS AUX_BANKS IMAGE
The supplied image is opened read-only. Each configuration gets a private disk.
"""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, "tools")
from installbin import Volume


BENCH = r"""
    for(const [name,source,expected] of [
        ['krok','t.c','KROK'],
        ['dir','record.c','16 42 kernel']
    ]){
        for(let i=1;i<=3;i++){
            // Keep path lengths identical across repeats. Each binary is new.
            const exe=name+i;
            const cmd='cc -o '+exe+' '+source;
            const begin=cpu.getCycles();
            await until(cmd,'');
            const compiled=cpu.getCycles();
            const build=screen().split('# '+cmd+'\n').at(-1).trim();
            assert.ok(build.includes('OBJECT BYTES'),cmd+' '+build);
            await until(exe,'');
            const end=cpu.getCycles();
            const output=screen().split('# '+exe+'\n').at(-1).trim();
            assert.ok(output.includes(expected),exe+' '+output);
            console.log('BENCH '+JSON.stringify({
                kib:(nb+1)*64,source,run:i,compile:compiled-begin,
                execute:end-compiled,expected
            }));
        }
    }
    return null;
"""


def main():
    deps, banks, filename = sys.argv[1:]
    source = Path("tests/test-apple2js.cjs").read_text()
    boot = "await until('','Cards: last scan');"
    assert boot in source
    source = source.replace("300000:80000", "9000000:80000")
    source = source.replace(boot, boot + BENCH, 1)
    disk = Volume(bytearray(Path(filename).read_bytes()))
    disk.file(2, "t.c", b'main(){puts("KROK");return 0;}\n', 0o100644)
    disk.file(2, "record.c", Path("pcc65/record.c").read_bytes(), 0o100644)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder/"deps").symlink_to(Path(deps).resolve())
        (folder/"boot.cjs").write_text(source)
        (folder/"private.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS=banks, TIMER="2", MB_SLOT="1", INIT_TEST="1",
                   IMAGE=str(folder/"private.po"))
        subprocess.run(["node", "boot.cjs", "--console"], cwd=folder, env=env,
                       check=True, timeout=600)


if __name__ == "__main__":
    main()
