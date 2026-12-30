#!/usr/bin/env python3
"""Run the five WIP14 X80 regression sessions on private disks.

Example: python3 tests/f77_native.py --deps "$deps" --image 265bsd-02718.po \
             --output /tmp/f77-results --jobs 5
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from installbin import Volume


# Each entry preserves the original session order and all expected output lines.
# These are the native programs, not the larger host-only translation corpus.
SESSIONS = {
    "a": {
        "chargs77": ['AXC'],
        "chrel77": ['1', '2'],
        "chidx77": ['2'],
        "chsub77": ['1BC 5', 'AB', '3'],
        "zargs77": ['2.000', '-3.000'],
        "zarray77": ['3.000', '-4.000'],
        "zdiv77": ['3.000', '4.000'],
    },
    "b": {
        "breal77": ['-1.250', '2.500'],
        "dfloat77": ['1.250', '-2.500'],
        "sqrt77": ['3.000'],
        "dsqrt77": ['4.000'],
        "exp77": ['2.718'],
        "trig77": ['0.000', '1.000'],
        "log77": ['0.000'],
        "iofmt77": ['12    -3', '12 -3'],
        "iotext77": ['N=  17!'],
        "mathname77": ['7.000', '4.000'],
    },
    "c": {
        "char77": ["Ab'c", 'XYZ', 'End = ok'],
        "chpad77": ['Q   AB'],
        "bmulti77": ['13', '-8'],
        "copyz77": ['0.000', '0.000'],
        "csmall77": ['6.000', '4.000', '5.000', '14.000'],
        "block77": ['7', '-3'],
        "equiv77": ['6', '9'],
        "equivcm77": ['8'],
        "arithif77": ['-1', '0', '1'],
        "compgoto77": ['20', '99'],
        "assgoto77": ['10', '20'],
    },
    "d": {
        "logif77": ['7', '9'],
        "common77": ['8', '20'],
        "save77": ['11', '12'],
        "blank77": ['6'],
        "stdata77": ['11', '-1', '12', '0'],
        "bounds77": ['7', '13'],
        "args": ['-8', '70001'],
        "matrix": ['17'],
        "func": ['12'],
        "float": ['3.000', '1.000'],
        "six": ['21', '7'],
        "realfunc": ['3.000'],
        "dblfunc": ['1.000'],
        "cube": ['19', '23'],
        "intr": ['17', '-2'],
    },
    "e": {
        "features": ['13'],
        "first": ['210009', '-34993'],
        "edges": ['-1'],
        "zero": ['7'],
        "spec77": ['9', '10'],
        "implicit77": ['8', '2.500'],
        "logical77": ['T', 'F', '2'],
        "power77": ['27', '-4'],
        "elseif77": ['2'],
        "powedge77": ['1', '4'],
        "mixed77": ['T', '2.250', '8.000', '-3'],
    },
}

# Use the shipped emulator harness. Enable its block counters in memory, and
# record a snapshot only once at the end of each session for a.out validation.
COMMANDS = r"""
    await until("mem", nb+" AUX BANKS");
    await until("ar t /lib/libF77.a", "f77f.o");
    await until("ar t /lib/libI77.a", "f77i.o");
    for (const [name, expected] of Object.entries(TEST_CASES)) {
        const start = cpu.getCycles(), rd = diskReads, wr = diskWrites;
        await until("f77 -x80 /"+name+".f /"+name, "F77 DRIVER OK");
        const cycles = cpu.getCycles() - start;
        const reads = diskReads - rd, writes = diskWrites - wr;
        await until("file /"+name, "executable");
        await until("/"+name, expected[expected.length-1]);
        const lines = screen().split("\n").map(line => line.trim());
        const pos = lines.lastIndexOf("# /"+name);
        assert.ok(pos >= 0, screen());
        const output = lines.slice(pos+1, -1);
        assert.deepStrictEqual(output, expected, screen());
        console.log("PASS", JSON.stringify({name,cycles,reads,writes,output}));
    }
    await until("fsck", "FSCK OK");
    fs.writeFileSync("result.po", Buffer.from((await sp.getBinary(1)).data));
    return null;
"""


def session(options, group, cases):
    """Boot the actual distribution, without replacing compilers or libraries."""
    script = (ROOT / "tests/test-apple2js.cjs").read_text()
    boot = "else await until('','Cards: last scan');"
    if script.count(boot) != 1 or "if(quick==='bench'){" not in script:
        raise RuntimeError("Unexpected Apple2js test harness")
    script = script.replace("if(quick==='bench'){", "if(true){", 1)
    script = script.replace("300000:80000", "900000:80000")
    script = script.replace(boot, boot + COMMANDS.replace("TEST_CASES", json.dumps(cases)))
    disk = Volume(bytearray(options.image.read_bytes()))
    for name in cases:
        source = ROOT / "ports/f77/tests" / (name + ".f")
        disk.file(2, source.name, source.read_bytes(), 0o100644)

    out = options.output / group
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder / "deps").symlink_to(options.deps.resolve())
        (folder / "boot.cjs").write_text(script)
        (folder / "test.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS="1", TIMER="2", MB_SLOT="1", INIT_TEST="1",
                   IMAGE=str(folder / "test.po"))
        with (out / "run.log").open("w") as log:
            process = subprocess.run(["node", "boot.cjs", "--console"], cwd=folder,
                                     env=env, stdout=log, stderr=subprocess.STDOUT,
                                     timeout=3600)
        if process.returncode:
            raise RuntimeError(f"Session {group} failed. See {out / 'run.log'}")
        result = Volume(bytearray((folder / "result.po").read_bytes()))
        entries = result.entries(2)
        for name in cases:
            data = result.bytes(entries[name])
            header = struct.unpack_from("<8H", data)
            if (header[0] != 0o407 or header[7] != 4 or
                    len(data) != 16 + header[1] + header[2]):
                raise RuntimeError(f"{name} has an invalid X80 header {header}")
            (out / name).write_bytes(data)
    print(f"Session {group} passed {len(cases)} programs, FSCK OK", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("deps", "image", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--cases", nargs="+", choices=sorted(
        case for group in SESSIONS.values() for case in group))
    args = parser.parse_args()
    with ThreadPoolExecutor(max_workers=args.jobs) as executor:
        tasks = []
        total = 0
        for group, tests in SESSIONS.items():
            cases = {name: lines for name, lines in tests.items()
                     if not args.cases or name in args.cases}
            if cases:
                tasks.append(executor.submit(session, args, group, cases))
                total += len(cases)
        for task in tasks:
            task.result()
    print(f"Passed {total} native X80 programs in {len(tasks)} sessions")


if __name__ == "__main__":
    main()
