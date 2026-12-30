"""Profile foreground X80 passes and SmartPort blocks on a private Apple2js disk."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, "tools")
from installbin import Volume

# Attribute time up to the following entry point, including loader overhead.
# The separate window counter only includes instructions fetched at $8000..$BFFF.
HOOK = """
                const pc=cpu.getPC();
                if (measure && (pc===0x8000||pc===0x7000) && cpu.read(pc)===76) {
                    const sig=Buffer.from(Array.from({length:96},(_,k)=>cpu.read(pc+k))).toString("hex");
                    mark(commands[sig]||"other");
                }
                const before=cpu.getCycles();
                cpu.step();
                if(measure && pc>=0x8000 && pc<0xc000) windowCycles+=cpu.getCycles()-before;
"""
BENCH = r"""
    const {mode,expected,commands}=JSON.parse(fs.readFileSync("case.json"));
    const trace=[];
    let windowCycles=0;
    function mark(name){
        trace.push([name,cpu.getCycles(),diskReads,diskWrites,windowCycles]);
    }
    mark("shell");
    measure=true;
    await until("f77 -"+mode+" demo.f demo","");
    measure=false;
    mark("end");
    console.log(screen());
    assert.ok(screen().split("\n").at(-2).trim()==="F77 DRIVER OK");
    await until("demo","");
    const result=screen().split("# demo\n").at(-1).split("\n").slice(0,-1).map(s=>s.trim()).filter(Boolean);
    console.log(screen());
    assert.deepStrictEqual(result,expected);
    await until("fsck","FSCK OK");
    fs.writeFileSync("final.po",Buffer.from((await sp.getBinary(1)).data));
    fs.writeFileSync("trace.json",JSON.stringify(trace));
    return null;
"""

def run():
    deps,banks,image,mode,case,report=sys.argv[1:]
    expected={"demo":["42"],"args":["-8","70001"],"features":["13"]}[case]
    disk=Volume(bytearray(Path(image).read_bytes()))
    commands={}
    for folder in ("bin","lib"):
        for name,ino in disk.entries(disk.entries(2)[folder]).items():
            if disk.size(ino)<112: continue
            start=next(disk.blocks(ino))*512+16
            if disk.data[start]==76:
                commands[disk.data[start:start+96].hex()]=name
    program=(b"      PROGRAM DEMO\n      INTEGER I\n      I=6*7\n      PRINT *,I\n      END\n"
             if case=="demo" else Path("ports/f77/tests/"+case+".f").read_bytes())
    disk.file(2,"demo.f",program,0o100644)
    source=Path("tests/test-apple2js.cjs").read_text()
    boot="await until('','Cards: last scan');"
    assert boot in source and source.count("cpu.step();")==1
    source=source.replace("if(quick==='bench'){","if(true){",1)
    source=source.replace("300000:80000","9000000:80000")
    source=source.replace("function step(){","let measure=false; function step(){")
    source=source.replace("cpu.step();",HOOK).replace(boot,boot+BENCH,1)
    with tempfile.TemporaryDirectory() as work:
        folder=Path(work)
        (folder/"deps").symlink_to(Path(deps).resolve())
        (folder/"boot.cjs").write_text(source)
        (folder/"case.json").write_text(json.dumps(dict(commands=commands,expected=expected,mode=mode)))
        (folder/"private.po").write_bytes(disk.data)
        env=dict(os.environ,BANKS=banks,TIMER="2",MB_SLOT="1",INIT_TEST="1",IMAGE=str(folder/"private.po"))
        subprocess.run(["node","boot.cjs","--console"],cwd=folder,env=env,check=True,timeout=900)
        out=Volume((folder/"final.po").read_bytes())
        exe=out.bytes(out.entries(2)["demo"])
        steps=json.loads((folder/"trace.json").read_text())
        profile=[[a[0]]+[j-i for i,j in zip(a[1:],b[1:])] for a,b in zip(steps,steps[1:])]
        result=dict(case=case,mode=mode,kib=64*(int(banks)+1),sha256=hashlib.sha256(exe).hexdigest(),
                    cycles=sum(s[1] for s in profile),reads=sum(s[2] for s in profile),
                    writes=sum(s[3] for s in profile),profile=profile)
        Path(report).write_text(json.dumps(result,indent=2)+"\n")
if __name__=="__main__":
    run()
