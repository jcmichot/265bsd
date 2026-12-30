"""Compile the Pascal output helpers on a private native PCC disk."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
root = here.parents[1]
sys.path.insert(0, str(root / "tools"))
from installbin import Volume

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("deps", type=Path)
parser.add_argument("disk", type=Path)
parser.add_argument("--update", action="store_true", help="replace staged objects")
args = parser.parse_args()
runner = (root / "tests/test-apple2js.cjs").read_text()
boot = "else await until('','Cards: last scan');"
assert runner.count(boot) == 1
job = """
    for (const helper of ['poutput','pprof','pwprint','ptext']) {
        await until('cc -kr -O -c -o '+helper+'.o '+helper+'.c','OBJECT BYTES');
    }
    await until('fsck','FSCK OK');
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
disk = Volume(bytearray(args.disk.read_bytes()))
output = (here / "output.c").read_bytes()
disk.file(2, "poutput.c", output, 0o100644)
disk.file(2, "pprof.c", output + (here / "profile.c").read_bytes(), 0o100644)
for helper in ("pwprint","ptext"):
    disk.file(2, helper+".c", (here/(helper+".c")).read_bytes(), 0o100644)
with tempfile.TemporaryDirectory() as work:
    folder = Path(work)
    (folder / "deps").symlink_to(args.deps.resolve())
    (folder / "boot.cjs").write_text(runner.replace(boot, boot + job))
    (folder / "test.po").write_bytes(disk.data)
    env = dict(os.environ, BANKS="1", TIMER="0", INIT_TEST="1",
               IMAGE=str(folder / "test.po"))
    subprocess.run(["node", "boot.cjs", "--console"], cwd=folder, env=env, check=True)
    after = Volume((folder / "post.po").read_bytes())
    for name in ("poutput", "pprof", "pwprint", "ptext"):
        obj = after.bytes(after.entries(2)[name + ".o"])
        path = here / (name + ".obj")
        if args.update:
            path.write_bytes(obj)
        assert obj == path.read_bytes()
        print(name, len(obj), "bytes")
