"""Measure repeated relocations with ld and ld32 on Apple2js.

Run once per image and AUX bank count. Use --reference OLD.json to
compare both output images.
"""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

TESTS = Path(__file__).resolve().parent
sys.path.insert(0, str(TESTS.parent / "tools"))
from installbin import Volume


PROBE = r"""
    const results={};
    async function measure(cmd, expected) {
        const start=cpu.getCycles(), rd=diskReads, wr=diskWrites;
        await until(cmd,'');
        const result={cycles:cpu.getCycles()-start, reads:diskReads-rd, writes:diskWrites-wr};
        const output=screen().split('# '+cmd+'\n').at(-1).trim();
        assert.ok(output.includes(expected),cmd+'\n'+output);
        assert.doesNotMatch(output,/ERROR|FAIL|\b(?:cc|pcc|ld|as):/i);
        console.log(cmd,result);
        return result;
    }
    await until('mem',nb+' AUX BANKS / '+(64+64*nb)+' KIB');
    await until('uname -v','2.65BSD');
    await measure('as -o repeat.o repeat.s','OBJECT BYTES');
    results.repeat={
        link:await measure('ld -o rep repeat.o','# _'),
        link32:await measure('ld32 -o rep32 repeat.o','# _')
    };
    await until('fsck','FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    fs.writeFileSync('results.json',JSON.stringify(results));
    return null;
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("deps", type=Path)
    parser.add_argument("banks", type=int, choices=[1, 7, 31])
    parser.add_argument("image", type=Path)
    parser.add_argument("report", type=Path)
    parser.add_argument("--reference", type=Path)
    args = parser.parse_args()
    disk = Volume(bytearray(args.image.read_bytes()))
    digest = hashlib.sha256(disk.data).hexdigest()
    # Exercise multiple 85-entry batches and words spanning output blocks.
    stress = ".globl _main\n_main: rts\n" + "".join(f".word _main+{i}\n" for i in range(520))
    disk.file(2, "repeat.s", stress.encode("ascii"), 0o100644)
    script = (TESTS / "test-apple2js.cjs").read_text()
    boot = "else await until('','Cards: last scan');"
    assert script.count(boot) == 1
    script = script.replace(boot, boot + PROBE)
    script = script.replace("if(quick==='bench'){", "if(true){", 1)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder / "deps").symlink_to(args.deps.resolve())
        (folder / "runner.cjs").write_text(script)
        (folder / "private.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS=str(args.banks), TIMER="0", MB_SLOT="0",
                   INIT_TEST="1", IMAGE=str(folder / "private.po"))
        subprocess.run(["node", "runner.cjs", "--console"], cwd=folder, env=env, check=True)
        results = json.loads((folder / "results.json").read_text())
        final = Volume((folder / "ready.po").read_bytes())

    artifacts = {}
    for name in ("rep", "rep32"):
        raw = final.bytes(final.entries(2)[name])
        assert raw, name
        artifacts[name] = base64.b64encode(raw).decode("ascii")
    kib = 64 * (1 + args.banks)
    if args.reference:
        old = json.loads(args.reference.read_text())
        assert old["kib"] == kib
        for name, encoded in artifacts.items():
            assert old["artifacts"][name] == encoded, f"{name} changed"
        print("PASS byte comparison")
    results.update(kib=kib, image_sha256=digest, artifacts=artifacts)
    args.report.write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
