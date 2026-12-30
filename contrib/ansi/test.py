"""Run native C89 checks on a private Apple2js disk, retaining all K&R files."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "tools"))
from installbin import Volume

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("image", type=Path)
parser.add_argument("deps", type=Path)
parser.add_argument("banks", choices=("1", "3", "7", "15", "31", "63"))
parser.add_argument("--direct", action="store_true", help="Bypass the shell cc selector")
parser.add_argument("--full", action="store_true", help="Also test translation phases and diagnostics")
args = parser.parse_args()
script = (root / "tests/test-apple2js.cjs").read_text()
mark = "await until('','Cards: last scan');"
assert mark in script
probe = r"""
    const cc = process.env.ANSI_DRIVER;
    async function check(cmd, expected) {
        const started = cpu.getCycles();
        await until(cmd,'');
        const result = screen().split('# '+cmd+'\n').at(-1).trim();
        assert.ok(result.includes(expected),cmd+'\n'+result);
        console.log(cmd,cpu.getCycles()-started,result.split('\n')[0]);
    }
    await check('/bin/pcc -E mode.c','KRSELECT');
    await check(cc+' -E mode.c','ANSISELECT');
    await check(cc+' -o typed typed.c','OBJECT BYTES');
    await check('typed','KROK');
    await check(cc+' -o hdr ansi-header.c','OBJECT BYTES');
    await check('hdr','KROK');
    await check('/bin/pcc -c krfun.c','OBJECT BYTES');
    await check(cc+' -c ansimain.c','OBJECT BYTES');
    await check('/bin/pcc -o both ansimain.o krfun.o','# _');
    await check('both','KROK');
    if(process.env.ANSI_FULL==='1'){
        await check(cc+' -32 -o x32 typed.c','OBJECT BYTES');
        await check('file x32','BRK32 executable');
        await check('x32','KROK');
        for(const name of ['phases','strings','literals','varargs']){
            await check(cc+' -o x'+name+' '+name+'.c','OBJECT BYTES');
            await check('x'+name,'KROK');
        }
        await check(cc+' -S bad-octal.c','constant');
        await check(cc+' -S overflow.c','integer range');
    }
    await check('fsck','FSCK OK');
    return null;
"""
script = script.replace(mark, mark + probe).replace("300000:80000", "2500000:80000")
with tempfile.TemporaryDirectory() as work:
    folder = Path(work)
    disk = Volume(bytearray(args.image.read_bytes()))
    for path in sorted(Path(__file__).with_name("tests").glob("*.c")):
        name = "overflow.c" if path.name == "long-overflow.c" else path.name
        disk.file(2, name, path.read_bytes(), 0o100644)
    image = folder / "test.po"
    image.write_bytes(disk.data)
    (folder / "deps").symlink_to(args.deps.resolve())
    (folder / "boot.cjs").write_text(script)
    env = dict(os.environ, BANKS=args.banks, TIMER="2", MB_SLOT="1",
               INIT_TEST="1", IMAGE=str(image), ANSI_FULL=str(int(args.full)),
               ANSI_DRIVER="/lib/cca" if args.direct else "cc -ansi")
    subprocess.run(["node", "boot.cjs", "--console"], cwd=folder, env=env, check=True)
