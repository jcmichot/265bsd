"""Time native K&R output on a private 265BSD volume under Apple2js.

Usage: python3 tests/krperf.py DEPS AUX_BANKS IMAGE REPORT.json [--irq] [--raw]
Use 1, 7 or 31 auxiliary banks for 128, 512 or 2048 KiB respectively.
--raw passes -O0 to versions supporting the optional optimization pass.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import statistics
import struct
import subprocess
import sys
import tempfile

TESTS = Path(__file__).resolve().parent
sys.path.insert(0, str(TESTS.parent / "tools"))
from installbin import Volume


# The first seven calls from main are benchmark functions defined before main.
# Measure the caller's JSR through the matching RTS, including nested calls.
# Pure workers never call the kernel. When interrupted inside a worker,
# suspend instruction accounting until the preempted PC resumes with the
# same program mapped. Elapsed cycles still include all scheduler work.
HOOK = r"""
                if (kr===null) {
                    cpu.step();
                } else {
                    const pc=cpu.getPC(), t=cpu.getCycles();
                    if (!kr.start && pc===0x8000 && cpu.read(pc)===0x20 &&
                        cpu.read(pc+3)===0x4c && cpu.read(pc+4)===6 && cpu.read(pc+5)===3) {
                        kr.start=t;
                        kr.main=cpu.read(pc+1)+256*cpu.read(pc+2);
                    }
                    // The SmartPort ROM calls an RTS at $0000 to identify
                    // its slot. Zero is also our inactive sentinel.
                    if (kr.paused && kr.paused===pc && cpu.read(0x8000)===0x20 &&
                        cpu.read(0x8001)+256*cpu.read(0x8002)===kr.main)
                        kr.paused=0;
                    if (kr.start && !kr.end && !kr.paused) {
                        if (pc===0x8003) {
                            kr.end=t;
                        } else if (kr.ret && kr.ret===pc) {
                            const name=workloads[kr.next++];
                            const {a,x}=cpu.getState();
                            assert.equal(a+256*x,expected[name],name);
                            kr.calls[name]={value:a+256*x, cycles:t-kr.begin, user:kr.user,
                                            instructions:kr.instructions, jsr:kr.jsr};
                            kr.ret=0;
                        } else if (!kr.ret && kr.next<workloads.length &&
                                   pc>=kr.main && pc<0x9c00 && cpu.read(pc)===0x20) {
                            const target=cpu.read(pc+1)+256*cpu.read(pc+2);
                            if (target>=0x8006 && target<kr.main) {
                                kr.ret=pc+3;
                                kr.begin=t;
                                kr.user=kr.instructions=kr.jsr=0;
                            }
                        }
                    }
                    cpu.step();
                    if (kr.ret && !kr.paused && pc>=0x8000 && pc<0x9c00) {
                        kr.user+=cpu.getCycles()-t;
                        kr.instructions++;
                        if (cpu.read(pc)===0x20) kr.jsr++;
                    }
                }
"""

PROBE = r"""
    // Check the return registers independently of the generated comparisons.
    const expected={counted:7468, constants:7744, indexed:3600, pointers:3600,
                    calls:7766, branches:4412, sorting:460};
    const workloads=Object.keys(expected);
    async function checkedCommand(cmd) {
        const before=cpu.getCycles();
        await until(cmd,'');
        const lines=screen().split('\n'), at=lines.lastIndexOf('# '+cmd);
        assert.ok(at>=0,screen());
        const reply=lines.slice(at+1,-1).join('\n').trim();
        console.log(cmd,cpu.getCycles()-before,reply);
        return reply;
    }
    const beforeBuild=cpu.getCycles();
    const command='cc -kr -mbrk '+(process.env.KR_RAW==='1'?'-O0 ':'')+'-o krperf krperf.c';
    const buildReply=await checkedCommand(command);
    const compile=cpu.getCycles()-beforeBuild;
    assert.match(buildReply,/OBJECT BYTES/);
    assert.doesNotMatch(buildReply,/ERROR|FAIL|\b(?:cc|pcc|ld|ld32|as):/i);
    const runs=[];
    for (let i=0; i<3; i++) {
        const before=cpu.getCycles();
        kr={next:0, calls:{}};
        const output=await checkedCommand('krperf');
        const elapsed=cpu.getCycles()-before;
        const r=kr;
        kr=null;
        assert.strictEqual(output,'KR PASS',JSON.stringify(r)+'\n'+screen());
        assert.ok(r.end>r.start && r.start>=before,JSON.stringify(r));
        assert.deepStrictEqual(Object.keys(r.calls),workloads);
        runs.push({command:elapsed, shell_load:r.start-before, program:r.end-r.start,
                   shell_return:elapsed-r.end+before, calls:r.calls});
    }
    assert.strictEqual(await checkedCommand('fsck'),'FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    fs.writeFileSync('results.json',JSON.stringify({command,compile,runs}));
    return null;
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("deps", type=Path)
    parser.add_argument("banks", type=int)
    parser.add_argument("image", type=Path)
    parser.add_argument("report", type=Path)
    parser.add_argument("--irq", action="store_true", help="Enable scheduler IRQs")
    parser.add_argument("--raw", action="store_true", help="Compile without c2 (-O0)")
    args = parser.parse_args()
    script = (TESTS / "test-apple2js.cjs").read_text()
    boot = "else await until('','Cards: last scan');"
    for old, new in [
        ("300000:80000", "9000000:80000"),
        ("function step(){", "let kr=null; function step(){"),
        ("cpu.step();", HOOK),
        ("resume=old;entry=now;", """resume=old;entry=now;
                        if(kr && kr.ret && !kr.paused) kr.paused=old;"""),
        (boot, boot + PROBE),
    ]:
        assert script.count(old) == 1, old
        script = script.replace(old, new)
    disk = Volume(bytearray(args.image.read_bytes()))
    image_hash = hashlib.sha256(disk.data).hexdigest()
    source = (TESTS / "krperf.c").read_bytes()
    disk.file(2, "krperf.c", source, 0o100644)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder / "deps").symlink_to(args.deps.resolve())
        (folder / "boot.cjs").write_text(script)
        (folder / "private.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS=str(args.banks), TIMER="2" if args.irq else "0",
                   MB_SLOT="1" if args.irq else "0", INIT_TEST="1",
                   KR_RAW=str(int(args.raw)), IMAGE=str(folder / "private.po"))
        subprocess.run(["node", "boot.cjs", "--console"], cwd=folder, env=env,
                       check=True, timeout=1800)
        results = json.loads((folder / "results.json").read_text())
        ready = Volume((folder / "ready.po").read_bytes())
        raw = ready.bytes(ready.entries(2)["krperf"])
    h = struct.unpack_from("<8H", raw)
    assert h[0] == 0o407 and h[5] == 0x8000 and h[7] in (0, 1), h
    assert raw[16] == 0x20 and raw[19:22] == b"\x4c\x06\x03"
    assert len(raw) == 16 + h[1] + h[2] + h[4] + h[6], h
    results.update(kib=(args.banks + 1) * 64, model="brk", irq=args.irq, size=len(raw),
                   image_sha256=image_hash, sha256=hashlib.sha256(raw).hexdigest(),
                   source_sha256=hashlib.sha256(source).hexdigest())
    # The median is taken over whole programs, preserving correlated IRQ costs.
    for run in results["runs"]:
        run["workers"] = sum(x["cycles"] for x in run["calls"].values())
        run["workers_user"] = sum(x["user"] for x in run["calls"].values())
    results["median"] = {key: statistics.median(r[key] for r in results["runs"])
                         for key in ("program", "workers", "workers_user", "command")}
    assert all(r["workers_user"] == results["median"]["workers_user"] for r in results["runs"])
    if not args.irq:
        assert all(r["workers"] == r["workers_user"] for r in results["runs"])
        assert all(r["calls"] == results["runs"][0]["calls"] for r in results["runs"])
    args.report.write_text(json.dumps(results, indent=2) + "\n")
    print("PASS", results["kib"], "KiB", len(raw), "bytes", results["median"])


if __name__ == "__main__":
    main()
