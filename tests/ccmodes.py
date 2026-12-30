"""Compile, inspect and execute each native cc language / memory model pair.

Run from the repository root with:
    python3 tests/ccmodes.py DEPS AUX_BANKS IMAGE
The supplied distribution image is read only. The temporary root volume
contains the source fixtures and the outputs of the actual 65C02 compiler.
"""
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, "tools")
from installbin import Volume


# Use different declaration styles, plus a preprocessor check. An accidental
# fallback to the other compiler cannot produce a passing executable.
SOURCES = {
    "kr.c": b"""sum(a,b)
int a,b;
{
    return a+b;
}
main(){
#ifdef __PCC_ANSI__
    return 1;
#else
    if(sum(24,18)==42)puts("KR PASS");
    return 0;
#endif
}
""",
    "ansi.c": b"""int sum(int a,int b){return a+b;}
int main(void){
#ifdef __PCC_ANSI__
    if(sum(24,18)==42)puts("ANSI PASS");
    return 0;
#else
    return 1;
#endif
}
""",
    "more.c": b"int more(void){return 42;}\n",
    "main.c": b"""int overlay(int);
int more(void);
int main(void){
    if(overlay(0))return 1;
    if(more()!=42)return 2;
    puts("OVERLAY PASS");
    return 0;
}
""",
}

MODELS = ("x80", "brk", "brk32")
INVALID = {
    "badlang": "-kr -ansi",
    "badmodel": "-mx80 -mbrk32",
    "badov": "-c -V more.o",
}

PROBE = r"""
    async function runCCProbe(cmd){
        const before=cpu.getCycles();
        await until(cmd,'');
        const lines=screen().split('\n');
        const at=lines.lastIndexOf('# '+cmd);
        assert.ok(at>=0,cmd+' missing from console\n'+screen());
        const reply=lines.slice(at+1,-1).join('\n').trim();
        console.log('CYCLES',nb,cpu.getCycles()-before,cmd,JSON.stringify(reply));
        return reply;
    }
    async function compile(cmd){
        const reply=await runCCProbe(cmd);
        assert.match(reply,/OBJECT BYTES/,cmd);
        assert.doesNotMatch(reply,/ERROR|FAIL|\b(?:cc|pcc|ld|ld32|as):/i,cmd);
    }
    async function checkExe(path,model,expected){
        const report=await runCCProbe('file '+path);
        assert.ok(report.startsWith(path+': BSD65 a.out 0407 65C02'),report);
        assert.ok(report.endsWith(' executable'),report);
        assert.equal(report.includes('BRK32'),model==='brk32',report);
        assert.equal(await runCCProbe(path),expected,path);
    }
    for(const lang of ['kr','ansi']){
        const expected=lang.toUpperCase()+' PASS';
        const cc='cc -'+lang+' ';
        await compile(cc+'-c '+lang+'.c');
        assert.match(await runCCProbe('file '+lang+'.o'),/0407 relocatable object$/);
        for(const model of MODELS){
            const name=lang+model;
            const prefix=cc+'-m'+model+' -o ';
            await compile(prefix+name+' '+lang+'.c');
            await checkExe(name,model,expected);

            // Separately compiled objects must go through the selected linker.
            const linked=name+'o';
            const reply=await runCCProbe(prefix+linked+' '+lang+'.o');
            assert.doesNotMatch(reply,/ERROR|FAIL|\b(?:cc|pcc|ld|ld32|as):/i);
            await checkExe(linked,model,expected);
        }
    }
    await compile('cc -ansi -c more.c');
    await compile('cc -ansi -mbrk32 -V more.o -o combo main.c');
    await checkExe('combo','brk32','OVERLAY PASS');
    for(const [name,flags] of Object.entries(INVALID)){
        const reply=await runCCProbe('cc '+flags+' -o '+name+' kr.c');
        assert.match(reply,/cc: incompatible options/i,name);
        assert.doesNotMatch(reply,/OBJECT BYTES/,name);
    }
    // A previous rejected invocation must leave the default output usable.
    await compile('cc -kr -mx80 kr.c');
    await checkExe('a.out','x80','KR PASS');
    assert.equal(await runCCProbe('fsck'),'FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
"""


def check_executable(volume, name, model, overlays=0):
    """Distinguish BRK from classic X80 even on versions of file with terse output."""
    inode = volume.entries(2)[name]
    raw = volume.bytes(inode)
    h = struct.unpack_from("<8H", raw)
    assert h[0] == 0o407 and h[1] > 0 and h[5] == 0x8000, (name, h)
    assert volume.word(volume.node(inode)) & 0o111, name
    if model == "brk32":
        assert h[7] == 1025 and raw[24:28] == b"BR32", (name, h)
        # The non-overlay supervisor has code at this offset instead.
        if overlays:
            assert raw[16+37] == overlays, (name, raw[16+37])
        assert len(raw) == 4112 + (h[4] << 16) + h[6], (name, h, len(raw))
        assert len(raw) == 4112 + raw[16+20]*2048 + 8192*overlays, name
    else:
        expected = (4,) if model == "x80" else (0, 1)
        assert h[7] in expected, (name, h)
        assert len(raw) == 16 + h[1] + h[2] + h[4] + h[6], name
    print("PASS", name, model, len(raw), "bytes")


def main():
    deps, banks, filename = sys.argv[1:]
    script = Path("tests/test-apple2js.cjs").read_text()
    boot = "else await until('','Cards: last scan');"
    assert script.count(boot) == 1
    script = script.replace("300000:80000", "9000000:80000")
    probe = PROBE.replace("MODELS", json.dumps(MODELS)).replace("INVALID", json.dumps(INVALID))
    disk = Volume(bytearray(Path(filename).read_bytes()))
    for name, body in SOURCES.items():
        disk.file(2, name, body, 0o100644)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder/"deps").symlink_to(Path(deps).resolve())
        (folder/"boot.cjs").write_text(script.replace(boot, boot + probe))
        (folder/"private.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS=banks, TIMER="2", MB_SLOT="1", INIT_TEST="1",
                   IMAGE=str(folder/"private.po"))
        subprocess.run(["node", "boot.cjs", "--console"], cwd=folder, env=env, check=True)
        ready = Volume(bytearray((folder/"ready.po").read_bytes()))
    assert not set(INVALID).intersection(ready.entries(2)), "Rejected command created output"
    for lang in ("kr", "ansi"):
        for model in MODELS:
            for suffix in ("", "o"):
                check_executable(ready, lang + model + suffix, model)
    check_executable(ready, "combo", "brk32", overlays=1)
    check_executable(ready, "a.out", "x80")
    print("PASS", (int(banks)+1)*64, "KiB")


if __name__ == "__main__":
    main()
