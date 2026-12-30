"""Native f77 smoke test. Arguments: DEPS AUX_BANKS IMAGE."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, "tools")
from installbin import Volume


BENCH = r"""
    const mode=process.env.MODE||"x80";
    const start=cpu.getCycles();
    await until("f77 -"+mode+" demo.f demo","");
    console.log(mode, nb, cpu.getCycles()-start, screen());
    assert.ok(screen().includes("F77 DRIVER OK"));
    await until("demo","");
    console.log(screen());
    assert.ok(screen().split("# demo\n").at(-1).includes("42"));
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
    disk.file(2,"demo.f",b"      PROGRAM DEMO\n      INTEGER I\n      I=6*7\n      PRINT *,I\n      END\n",0o100644)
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
