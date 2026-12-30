"""Profile nine V7 libc calls in native K&R executables under Apple2js.

Run python3 tests/v7perf.py DEPS AUX_BANKS IMAGE REPORT.json [--model MODEL]. For 128 KiB,
512 KiB and 2 MiB use 1, 7 and 31 AUX banks. The guest compiles one object
and links it separately so the caller hash can be compared across builds.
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


# Recognize each startup stub before main. Track the first nine calls
# from main, including each JSR, the callee and nested helpers through RTS.
# The separate object relocation check below confirms all nine call sites.
HOOK = r"""
                if (probe && !probe.end) {
                    const pc=cpu.getPC(), t=cpu.getCycles();
                    // Inspect only the active 65C02 mapping. BRK32 switches
                    // from the supervisor in MAIN to the AUX page at $0800.
                    if (!probe.start) {
                        if (v7Model==='brk' && pc===0x8000 && cpu.read(pc)===0x20 &&
                            cpu.read(pc+3)===0x4c && word(pc+4)===0x0306) {
                            probe.start=t;
                            probe.main=word(pc+1);
                            probe.leave=pc+3;
                        } else if (v7Model==='x80' && pc===0x8000 &&
                                   cpu.read(pc)===0x4c && word(pc+1)===0x8003 &&
                                   word(pc+3)===0x2885 && word(pc+5)===0x2986) {
                            probe.start=t;
                        } else if (v7Model==='brk32' && pc===0x0800 &&
                                   cpu.read(pc)===0x4c && cpu.read(word(pc+1))===0x20 &&
                                   word(pc+26)>=0x0a00) {
                            probe.start=t;
                            probe.main=word(pc+26);
                            probe.leave=word(pc+1)+3;
                        }
                    }
                    // crtx80 makes a single direct call to main. It restores
                    // the caller's stack pointer after the return.
                    if (probe.start && !probe.main && v7Model==='x80' &&
                        pc>=0x8003 && pc<0x8100 && cpu.read(pc)===0x20) {
                        probe.main=word(pc+1);
                        probe.leave=pc+3;
                    }
                    if (probe.main && pc!==0x8000) {
                        if (probe.active && pc===probe.active.site+3) {
                            const call=probe.active;
                            const {a,x,sp:stack}=cpu.getState();
                            assert.equal(stack,call.stack,call.name+' stack');
                            const value=a+256*x;
                            checkResult(call.name,call.arg,value);
                            probe.calls[call.name]={site:call.site, target:call.target,
                                cycles:t-call.begin, instructions:call.instructions,
                                jsr:call.jsr, result:value};
                            probe.active=null;
                        }
                        if (pc===probe.leave) {
                            probe.end=t;
                        } else if (!probe.active && probe.next<names.length &&
                                   pc>=probe.main && pc<probe.main+2048 && cpu.read(pc)===0x20) {
                            const {a,x,sp:stack}=cpu.getState();
                            probe.active={name:names[probe.next++],site:pc,target:word(pc+1),
                                          arg:a+256*x,stack,begin:t,instructions:0,jsr:0};
                        }
                        if (probe.active) {
                            assert.ok(pc>=probe.main && pc<probe.main+7168,'unexpected callee PC '+pc);
                            probe.active.instructions++;
                            if (cpu.read(pc)===0x20) probe.active.jsr++;
                        }
                    }
                }
                cpu.step();
"""

PROBE = r"""
    const v7Model=process.env.V7_MODEL;
    const names=['strlen','strcpy','strcat','strcmp','strncpy','strncat','strncmp','abs','atoi'];
    const source='ABCDEFGHIJKLMNOPQRSTUVWXYZ012345';
    const tail='abcdefghijklmnopqrstuvwxyz678901';
    function word(p) {return cpu.read(p)+256*cpu.read(p+1);}
    function checkResult(name,arg,value) {
        const expected={strlen:32,strcmp:65535,strncmp:0,abs:12345,atoi:65536-12345};
        const copied={strcpy:source+'\0',strcat:source+tail+'\0',
                      strncpy:source+'\0'.repeat(8),strncat:source+tail.slice(0,24)+'\0'};
        if (name in copied) {
            assert.equal(value,arg,name+' pointer');
            for (const [i,c] of [...copied[name]].entries())
                assert.equal(cpu.read(arg+i),c.charCodeAt(0),name+' byte '+i);
        } else {
            assert.equal(value,expected[name],name+' A/X');
        }
    }
    async function run(command) {
        const start=cpu.getCycles();
        await until(command,'');
        const text=screen().split('\n'), at=text.lastIndexOf('# '+command);
        assert.ok(at>=0,screen());
        const output=text.slice(at+1,-1).join('\n').trim();
        const cycles=cpu.getCycles()-start;
        console.log(command,cycles,output);
        return {output,cycles};
    }
    const compiler='cc -kr -O -c v7perf.c', linker='cc -kr -m'+v7Model+' -o v7perf v7perf.o';
    const build=await run(compiler);
    assert.match(build.output,/^OBJECT BYTES [0-9]+$/);
    const link=await run(linker);
    assert.equal(link.output,'');
    const runs=[];
    for (let i=0;i<3;i++) {
        const before=cpu.getCycles();
        probe={next:0,calls:{}};
        const result=await run('v7perf');
        const p=probe;
        probe=null;
        assert.equal(result.output,'V7 PASS');
        assert.ok(p.end>p.start && p.start>=before);
        assert.deepStrictEqual(Object.keys(p.calls),names);
        runs.push({command:result.cycles,program:p.end-p.start,
                   library:Object.values(p.calls).reduce((s,c)=>s+c.cycles,0),calls:p.calls});
    }
    assert.equal((await run('fsck')).output,'FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    fs.writeFileSync('profile.json',JSON.stringify({compiler,linker,compile:build.cycles,
                                                    link:link.cycles,runs}));
    return null;
"""


def call_sites(obj, origin):
    """Read 265BSD object relocations. The startup size depends on the ABI."""
    magic, code, data, _, syms, _, reloc, flags = struct.unpack_from("<8H", obj)
    assert magic == 0o407 and flags == 128 and reloc % 6 == 0
    start = 16 + code + data
    table = start + reloc
    assert len(obj) == table + syms and obj[-6:-2] == b"N65!"
    for at in range(start, table, 6):
        pos, kind, low, add = struct.unpack_from("<HBBH", obj, at)
        if not (kind & 3) and pos and obj[16 + pos - 1] == 0x20:
            index = low + ((kind >> 2) << 8)
            _, scope, symbol = struct.unpack_from("<Hc13s", obj, table + index * 16)
            assert scope == b"U" and add == 0
            yield origin + pos - 1, symbol.rstrip(b"\0").decode()


def digest(contents):
    return hashlib.sha256(contents).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("deps", type=Path)
    parser.add_argument("banks", type=int)
    parser.add_argument("image", type=Path)
    parser.add_argument("report", type=Path)
    parser.add_argument("--model", default="brk", choices=("brk", "brk32", "x80"))
    args = parser.parse_args()
    script = (TESTS / "test-apple2js.cjs").read_text()
    boot = "else await until('','Cards: last scan');"
    for old, new in [
        ("function step(){", "let probe=null; function step(){"),
        ("cpu.step();", HOOK),
        (boot, boot + PROBE),
    ]:
        assert script.count(old) == 1, old
        script = script.replace(old, new)
    disk = Volume(bytearray(args.image.read_bytes()))
    image_hash = digest(disk.data)
    libdir = disk.entries(2)["lib"]
    libs = disk.entries(libdir)
    selected = {"brk":"libc.a", "brk32":"libc32.a", "x80":"libcx.a"}[args.model]
    library_hash = digest(disk.bytes(libs[selected]))
    source = (TESTS / "v7perf.c").read_bytes()
    disk.file(2, "v7perf.c", source, 0o100644)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder / "deps").symlink_to(args.deps.resolve())
        (folder / "boot.cjs").write_text(script)
        (folder / "private.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS=str(args.banks), TIMER="0", MB_SLOT="0",
                   INIT_TEST="1", V7_MODEL=args.model, IMAGE=str(folder / "private.po"))
        subprocess.run(["node", "boot.cjs", "--console"], cwd=folder, env=env,
                       check=True, timeout=600)
        results = json.loads((folder / "profile.json").read_text())
        after = Volume((folder / "ready.po").read_bytes())
        obj, raw = [after.bytes(after.entries(2)[f]) for f in ("v7perf.o", "v7perf")]
    h = struct.unpack_from("<8H", raw)
    assert h[0] == 0o407 and h[5] == 0x8000
    file_start, base = 16, 0x8000
    if args.model == "brk32":
        assert h[7] == 1025 and raw[24:28] == b"BR32"
        assert len(raw) == 4112 + (h[4] << 16) + h[6]
        file_start, base = 4112, 0x0800
        # The benchmark is small and dense. Reject sparse images here.
        pages = raw[16+20]
        assert list(raw[16+21:16+21+pages]) == [8+8*i for i in range(pages)]
        origin = base + len(disk.bytes(libs["pccboot"]))
    else:
        assert len(raw) == 16 + h[1] + h[2] + h[4] + h[6]
        if args.model == "brk":
            assert h[7] in (0, 1)
            assert raw[16] == 0x20 and raw[19:22] == b"\x4c\x06\x03"
            origin = base + 6
        else:
            assert h[7] == 4 and raw[16:19] == b"\x4c\x03\x80"
            startup = struct.unpack_from("<8H", disk.bytes(libs["crtx80.o"]))
            origin = base + 3 + sum(startup[1:4])
    sites = dict(call_sites(obj, origin))
    calls = results["runs"][0]["calls"]
    for name, call in calls.items():
        assert sites[call["site"]] == "_" + name, (name, call, sites)
        offset = file_start + call["site"] - base
        assert raw[offset] == 0x20
        assert struct.unpack_from("<H", raw, offset + 1)[0] == call["target"]
    assert all(r["calls"] == calls for r in results["runs"])
    results.update(kib=(args.banks + 1) * 64, model=args.model, irq=False,
                   size=len(raw), object_bytes=len(obj), object_sha256=digest(obj),
                   source_sha256=digest(source), sha256=digest(raw),
                   image_sha256=image_hash, library_sha256=library_hash)
    results["median"] = {key: statistics.median(r[key] for r in results["runs"])
                         for key in ("library", "program", "command")}
    args.report.write_text(json.dumps(results, indent=2) + "\n")
    print("PASS", results["kib"], "KiB", len(raw), "bytes", results["median"])


if __name__ == "__main__":
    main()
