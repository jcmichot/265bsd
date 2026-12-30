"""Profile one native Pascal executable with matching cc65 debug labels."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root / 'tools'))
from rebuild_v7lib import Volume, read_file

deps, image, runtime, name = sys.argv[1:]
if name not in ("matrix", "xbench", "xmix"):
    raise SystemExit("expected matrix, xbench or xmix")
runtime = Path(runtime)
labels = {s[2]: int(s[1],16) for s in
          (line.split() for line in (runtime/'labels').read_text().splitlines())}
# Confirm that the debug build preserved every byte of the installed runtime.
disk = Volume(Path(image).read_bytes())
obj = 'pplus.o' if name == 'xmix' else 'pnum.o'
assert read_file(disk,'/lib/'+obj)==(runtime/obj).read_bytes()
probe = r"""
    const name=process.env.CASE, exe='/p'+name;
    await until('cd /usr/local/pascal','');
    await until('pc -o '+exe+' '+name+'.p','PC DRIVER OK');
    const start=cpu.getCycles();
    tracing=true;
    await until(exe, name==='xmix'?'70009':name==='matrix'?'2513':'117');
    tracing=false;
    console.log(JSON.stringify({name,nb,total:cpu.getCycles()-start,
        entry:entered-start,firstBody:beginBody-start,pages,pageCycles,allocations,addresses,capacity}));
    await until('fsck','FSCK OK');
    return null;
"""
hook = """
    let tracing=false,entered=0,beginBody=0,previousPC=0,returnPC=0,beginPage=0,
        pages=0,pageCycles=0,allocations=0,addresses=0,capacity=0;
    function step(){
        if(tracing){
            const pc=cpu.getPC();
            if(pc===32768 && !entered){
                entered=cpu.getCycles();
                // Controlled alignment experiment on a private 0.27.25 image.
                // Reserve the 72 bytes freed by the shorter generated program.
                if(process.env.PAD72){
                    const end=cpu.read(0x8006)+256*cpu.read(0x8007)+72;
                    if(end>=0xbe00)throw Error('no padding space');
                    main.write(128,6,end&255);
                    main.write(128,7,end>>8);
                }
            }
            if(entered){
                if(pc===32771&&!beginBody){
                    beginBody=cpu.getCycles();
                    capacity=cpu.read(CAP)+256*cpu.read(CAP+1);
                }
                if(pc===PAGE){
                    pages++;
                    returnPC=previousPC+3;
                    beginPage=cpu.getCycles();
                }
                if(pc===returnPC && returnPC){
                    pageCycles+=cpu.getCycles()-beginPage;
                    returnPC=0;
                }
                if(pc===ALLOC)allocations++;
                if(pc===ADDR)addresses++;
            }
            previousPC=pc;
        }
"""
for key,sym in [('CAP','capacity'),('PAGE','page65'),('ALLOC','faralloc'),('ADDR','address')]:
    hook=hook.replace(key,str(labels['._'+sym]))
script=(root/'tests/test-apple2js.cjs').read_text()
boot="else await until('','Cards: last scan');"
script=script.replace('function step(){',hook).replace(boot,boot+probe)
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(deps).resolve())
    (folder/'runner.cjs').write_text(script)
    (folder/'private.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=os.getenv('BANKS','1'),CASE=name,TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(folder/'private.po'))
    subprocess.run(['node','runner.cjs','--console'],cwd=folder,env=env,check=True)
