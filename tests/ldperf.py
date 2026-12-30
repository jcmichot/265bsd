"""Measure ld, ld32, /bin/as and native cc with both PCC front ends on Apple2js.

Run once per image and AUX bank count. Use --reference OLD.json to
compare assembly, object and executable bytes for each dialect.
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


# Use identical loop and call bodies to exercise short branches, absolute
# references, external symbols and literal data on both compiler paths.
PROGRAM = """int combine(int a, int b)
{
    return a * 3 + b;
}

int sum(int n)
{
    int i, s;
    s = 0;
    for (i = 0; i < n; i++) {
        if (i < 25)
            s += i & 7;
        else
            s += combine(i, 7) & 31;
    }
    return s;
}

int main(void)
{
    if (sum(100) == EXPECTED)
        puts80("AS PASS");
    return 0;
}
""".replace("EXPECTED", str(sum(i & 7 if i < 25 else (i * 3 + 7) & 31 for i in range(100))))
KR = (PROGRAM.replace("int combine(int a, int b)", "combine(a,b)\nint a,b;")
      .replace("int sum(int n)", "sum(n)\nint n;")
      .replace("int main(void)", "main()"))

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
    for (const mode of ['kr','ansi']) {
        const cc='cc -'+mode, name='test'+mode;
        results[mode]={
            generate:await measure(cc+' -S '+name+'.c','# _'),
            assemble:await measure('as -o '+name+'.o '+name+'.s','OBJECT BYTES'),
            link:await measure('ld /lib/crt0.o '+name+'.o -lc -o plain'+mode,'# _'),
            run:await measure('plain'+mode,'AS PASS'),
            link32:await measure('ld32 /lib/crt0.o '+name+'.o -lc -o aux'+mode,'# _'),
            run32:await measure('aux'+mode,'AS PASS'),
            compile:await measure(cc+' -o '+name+' '+name+'.c','OBJECT BYTES'),
            execute:await measure(name,'AS PASS')
        };
    }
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
    for mode, source in [('kr', KR), ('ansi', PROGRAM)]:
        disk.file(2, 'test' + mode + '.c', source.encode('ascii'), 0o100644)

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
    for mode in ("kr", "ansi"):
        for suffix in (".s", ".o", ""):
            name = "test" + mode + suffix
            raw = final.bytes(final.entries(2)[name])
            assert raw, name
            if suffix == ".o":
                header = struct.unpack_from("<8H", raw)
                assert header[0] == 0o407 and header[7] & 128, header
            artifacts[name] = base64.b64encode(raw).decode("ascii")
            print(name, len(raw), hashlib.sha256(raw).hexdigest())
        for prefix in ("plain", "aux"):
            name = prefix + mode
            artifacts[name] = base64.b64encode(final.bytes(final.entries(2)[name])).decode("ascii")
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
