"""Native cc -V tests for classic BRK, X80 and BRK32, using an isolated V7 volume.

Run python3 tests/ccwin.py DEPS AUX_BANKS IMAGE from the source root.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from ccmodes import Volume, check_executable


# PCC currently emits a separate definition for "extern int value" in
# each unit. Access the shared resident global through a resident function.
# Return distinct values so a stale mapping cannot pass by coincidence.
MAIN = """int value;
ADD_DECL{
    value=value+n;
    return value;
}
MAIN_DECL{
    value=10;
    if(overlay(0)||alpha()!=117||value!=17)return 1;
    if(overlay(1)||beta()!=234||value!=34)return 2;
    if(overlay(0)||alpha()!=141||value!=41)return 3;
    if(overlay(2)!=-1||overlay(256)!=-1)return 4;
    puts("OVERLAYS PASS");
    return 0;
}
"""
FIRST = """ADD_PROTO
ALPHA_DECL{
    return add(7)+100;
}
"""
SECOND = """ADD_PROTO
BETA_DECL{
    return add(17)+200;
}
"""
SENTINEL = b"existing side file\n"


def install_fixtures(volume):
    for lang in ("kr", "ansi"):
        if lang == "kr":
            main = "main()"
            add, prototype = "add(n) int n;", ""
            first, second = "alpha()", "beta()"
        else:
            main = "int overlay(int); int alpha(void); int beta(void);\nint main(void)"
            add, prototype = "int add(int n)", "int add(int);"
            first, second = "int alpha(void)", "int beta(void)"
        for suffix, code in (
            ("main", MAIN.replace("MAIN_DECL", main)),
            ("a", FIRST.replace("ALPHA_DECL", first)),
            ("b", SECOND.replace("BETA_DECL", second)),
        ):
            code = code.replace("ADD_DECL", add).replace("ADD_PROTO", prototype)
            volume.file(2, lang + suffix + ".c", code.encode(), 0o100644)
    for model in ("x80", "brk"):
        volume.file(2, "keep" + model + ".ov", SENTINEL, 0o100644)


PROBE = r"""
    async function probeWin(cmd){
        const start=cpu.getCycles();
        await until(cmd,'');
        const lines=screen().split('\n');
        const at=lines.lastIndexOf('# '+cmd);
        assert.ok(at>=0,cmd+' missing from console\n'+screen());
        const reply=lines.slice(at+1,-1).join('\n').trim();
        console.log('CYCLES',nb,cpu.getCycles()-start,cmd,JSON.stringify(reply));
        return reply;
    }
    for(const lang of ['kr','ansi']){
        const driver='cc -'+lang+' ';
        for(const unit of ['main','a','b']){
            const reply=await probeWin(driver+'-c '+lang+unit+'.c');
            assert.match(reply,/OBJECT BYTES/);
        }
        const overlays=' -V '+lang+'a.o -V '+lang+'b.o';
        for(const model of ['x80','brk','brk32']){
            const link=driver+'-m'+model+' -o ';
            for(const ext of ['c','o']){
                const name=lang+model+ext;
                const cmd=link+name+' '+lang+'main.'+ext+overlays;
                const reply=await probeWin(cmd);
                if(ext==='c')assert.match(reply,/OBJECT BYTES/,cmd);
                assert.doesNotMatch(reply,/ERROR|FAIL|\b(?:cc|pcc|ld|ld32|as):/i,cmd);
                const report=await probeWin('file '+name);
                assert.match(report,/0407 65C02 .*executable$/);
                assert.equal(report.includes('BRK32'),model==='brk32',report);
                assert.equal(await probeWin(name),'OVERLAYS PASS',name);
            }
            if(model==='brk32')continue;  // overlays live inside this executable
            // The executable does not exist. Rejection must be caused by
            // the existing side file, whose contents are checked on disk.
            const collision=await probeWin(link+'keep'+model+' '+lang+'main.o'+overlays);
            assert.match(collision,/(ld|cc):/i);
        }
    }
    assert.equal(await probeWin('fsck'),'FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
"""


def verify(volume):
    entries = volume.entries(2)
    for model in ("x80", "brk"):
        stem = "keep" + model
        assert stem not in entries, stem
        assert volume.bytes(entries[stem + ".ov"]) == SENTINEL
        for lang in ("kr", "ansi"):
            for ext in ("c", "o"):
                name = lang + model + ext
                check_executable(volume, name, model)
                side = volume.bytes(entries[name + ".ov"])
                assert side, name
                print("PASS", name + ".ov", len(side), "bytes")
    for lang in ("kr", "ansi"):
        for ext in ("c", "o"):
            name = lang + "brk32" + ext
            check_executable(volume, name, "brk32", overlays=2)
            assert name + ".ov" not in entries
    assert not {".pcc.o", ".pcc.s", ".c2.s"} & volume.entries(entries["tmp"]).keys()


def main():
    deps, banks, filename = sys.argv[1:]
    script = Path("tests/test-apple2js.cjs").read_text()
    boot = "else await until('','Cards: last scan');"
    assert script.count(boot) == 1
    script = script.replace("300000:80000", "9000000:80000")
    disk = Volume(bytearray(Path(filename).read_bytes()))
    install_fixtures(disk)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder/"deps").symlink_to(Path(deps).resolve())
        (folder/"boot.cjs").write_text(script.replace(boot, boot + PROBE))
        (folder/"private.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS=banks, TIMER="2", MB_SLOT="1", INIT_TEST="1",
                   IMAGE=str(folder/"private.po"))
        subprocess.run(["node", "boot.cjs", "--console"], cwd=folder, env=env, check=True)
        verify(Volume(bytearray((folder/"ready.po").read_bytes())))
    print("PASS", (int(banks)+1)*64, "KiB")


if __name__ == "__main__":
    main()
