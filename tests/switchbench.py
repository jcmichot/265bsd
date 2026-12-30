"""Profile classic and extended command calls on a private Apple II image.

Run from the source root:
    python3 tests/switchbench.py DEPS AUX_BANKS IMAGE [KERNEL_LABELS]
Use the kernel.lbl that matches IMAGE. JSON results go to stdout.
"""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, "tools")
from aout import image
from installbin import Volume


def command_images(folder):
    """Build the same window.c payload for each ABI, plus LDA #0 / RTS."""
    objects = []
    for path in map(Path, ("x80/start.s", "x80/lib.c", "tests/window.c")):
        local = folder / path.name
        local.write_bytes(path.read_bytes())
        obj = local.with_suffix(".o")
        subprocess.run(["cl65", "-t", "none", "--cpu", "65c02", "-Os",
                        "-I", "x80", "-D", "BSD65_SOURCE_TREE",
                        "-c", "-o", obj, local], check=True)
        objects.append(obj)

    for suffix, cfg, origin in [("16", "x", 0x8000), ("20", "x20", 0x7000)]:
        subprocess.run(["ld65", "-C", f"x80/{cfg}.cfg", "-o", folder/"app",
                        *objects, "none.lib"], check=True)
        yield "ret"+suffix, origin, bytes([0xa9, 0x00, 0x60])
        yield "win"+suffix, origin, (folder/"app").read_bytes()


SAMPLER = r"""
    const symbols=JSON.parse(process.env.PROFILE_LABELS);
    let watch=null;
    // At a JSR target the top two bytes hold the address preceding
    // the return PC. Read only the hardware stack, without adding cycles.
    function returnPC(){
        const sp=cpu.getState().sp;
        const lo=main.read(1,(sp+1)&255);
        const hi=main.read(1,(sp+2)&255);
        return ((hi<<8)+lo+1)&0xffff;
    }
    function sample(pc){
        const w=watch;
        if(!w)return;
        if(pc===w.entry && w.signature.every((byte,i)=>main.read(pc>>8,i)===byte)){
            assert.equal(w.called,undefined);
            w.called=cpu.getCycles();
            // The file is unpadded. Even its partial final page and the
            // unused arena must be zero before the first instruction.
            for(let a=w.entry+w.size; a<0xc000; a++)
                assert.equal(main.read(a>>8,a&255),0,"arena "+a.toString(16));
            w.back=returnPC();
        }
        if(pc===w.back){
            w.returned=cpu.getCycles();
            w.back=-1;
            assert.equal(cpu.getState().a,0);
        }
        if(!w.wide)return;
        if(pc===symbols._wideCall){
            assert.equal(w.begin,undefined);
            w.begin=cpu.getCycles();
            w.done=returnPC();
        }
        if(pc===w.done){
            w.end=cpu.getCycles();
            w.done=-1;
            assert.equal(cpu.getState().a,0);
        }
        // Exclude the application. Charge nested calls to the outermost
        // named component so a V7 cache hit is not billed twice.
        if(w.begin===undefined || w.end!==undefined ||
           (w.called!==undefined && w.returned===undefined))return;
        if(w.pending && pc===w.pending.resume){
            w.parts[w.pending.name]+=cpu.getCycles()-w.pending.start;
            if(w.pending.name==='read'){
                // The 0.27.14 gate now prepares the remaining arena. Include
                // everything up to the application's first instruction.
                w.postRead=cpu.getCycles();
            }
            w.pending=null;
        }
        if(w.postRead!==undefined && w.called===undefined)return;
        if(!w.pending){
            let name;
            if(pc===symbols._moveblock)name='move';
            if(pc===symbols._saveVars)name='vars';
            if(pc===symbols._nodeRead)name='read';
            if(pc===symbols._io)name='io';
            // The 0.27.16 stub calls the tail jump in the temporary
            // fill loop before loading the executable. Sample only once.
            if(pc===0x6ef3 && !w.parts.fill)name='fill';
            if(name)w.pending={name,start:cpu.getCycles(),resume:returnPC()};
        }
    }
"""

RUN = r"""
    const trials=[];
    for(const test of JSON.parse(process.env.COMMAND_CASES)){
        for(let i=0;i<3;i++){
            const wide=test.entry===0x7000;
            const workload=test.name.startsWith("win");
            const cmd=test.name+(workload?" "+'abc'[i]:"");
            const start=cpu.getCycles();
            watch={...test,wide,parts:{move:0,vars:0,read:0,io:0,fill:0}};
            await until(cmd,'');
            const total=cpu.getCycles()-start;
            const w=watch;
            watch=null;
            if(workload)assert.ok(screen().split('# '+cmd+'\n').at(-1).includes("WINDOW OK"));
            assert.ok(w.returned>w.called,cmd+" did not execute");
            const trial={cmd,run:i+1,total,body:w.returned-w.called};
            if(wide){
                assert.ok(w.begin<w.called && w.returned<w.end,cmd+" mismatched labels");
                assert.ok(!w.pending);
                trial.enter=w.called-w.begin;
                trial.leave=w.end-w.returned;
                trial.gate=trial.enter+trial.leave;
                trial.parts=w.parts;
                assert.ok(w.postRead<=w.called,cmd+' missing executable read');
                trial.parts.afterRead=w.called-w.postRead;
                trial.parts.other=trial.gate-Object.values(w.parts).reduce((a,b)=>a+b,0);
            }
            trials.push(trial);
        }
    }
    console.log("BENCH "+JSON.stringify(trials));
    return null;
"""


def main():
    deps, banks, filename, *options = sys.argv[1:]
    labels = Path(options[0] if options else "tests/symbols/kernel.lbl")
    symbols = {parts[2][1:]: int(parts[1], 16)
               for line in labels.read_text().splitlines()
               if (parts := line.split()) and parts[0] == "al"}
    keys = ("_wideCall", "_moveblock", "_saveVars", "_nodeRead", "_io")
    trace = {key: symbols[key] for key in keys if key in symbols}
    assert "_wideCall" in trace
    source = Path("tests/test-apple2js.cjs").read_text()
    step = "    function step(){"
    boot = "await until('','Cards: last scan');"
    assert step in source and boot in source
    source = source.replace(step, SAMPLER + step + "\n        sample(cpu.getPC());", 1)
    source = source.replace(boot, boot + RUN, 1)
    disk = Volume(bytearray(Path(filename).read_bytes()))
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder/"deps").symlink_to(Path(deps).resolve())
        (folder/"boot.cjs").write_text(source)
        tests = []
        for name, origin, raw in command_images(folder):
            disk.file(10, name, image(raw, 4, entry=origin), 0o101555)
            tests.append(dict(name=name, entry=origin, size=len(raw), signature=list(raw[:12])))
        (folder/"private.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS=banks, TIMER="2", MB_SLOT="1", INIT_TEST="1",
                   IMAGE=str(folder/"private.po"), COMMAND_CASES=json.dumps(tests),
                   PROFILE_LABELS=json.dumps(trace))
        log = subprocess.check_output(["node", "boot.cjs", "--console"], cwd=folder,
                                      env=env, text=True, timeout=420)
        trials, = [json.loads(row[6:]) for row in log.splitlines() if row.startswith("BENCH ")]
        print(json.dumps(dict(image=Path(filename).name, kib=64*(int(banks)+1),
                              trials=trials), indent=2))


if __name__ == "__main__":
    main()
