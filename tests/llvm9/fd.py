"""Injecter une sonde BRK V7 sur une copie de disque et tracer les retours."""
from pathlib import Path
import sys,os,subprocess
sys.path.insert(0,'../tools')
from installbin import Volume
from aout import image
variant,banks=sys.argv[1:]
base='../265bsd-02734.po' if variant=='cc' else 'out/bsd65.po'
disk=Volume(bytearray(Path(base).read_bytes()))
# Le programme est déroulé. Chaque BRK et son adresse de retour sont uniques.
ops=[3,4,19]*21
probe=bytearray()
for op in ops:
    probe.extend([0xa9,255,0x8d,4,0x9f,0,op,0xea])
for ch in b'KEND\n':
    probe.extend([0xa9,ch,0x20,0,3])
probe.extend([0,1])
disk.file(2,'kbench',image(bytes(probe),0),0o100555)
name=f'w/invalid{banks}'
Path(name+'.po').write_bytes(disk.data)
src=Path('../tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace('    function step(){',"""
    let trace=false, index=0, t0, ts, ret, stack, duration;
    const calls=JSON.parse(process.env.OPS);
    function step(){
        if(trace && index<calls.length){
            const pc=cpu.getPC(), target=0x8005+8*index;
            if(pc===target && cpu.read(pc)===0 && cpu.read(pc+1)===calls[index]){
                t0=cpu.getCycles();duration=undefined;ret=-1;
            }else if(pc===target+2 && t0!==undefined){
                assert.equal(cpu.getState().a,255);
                assert.equal(cpu.read(0x9f03),255);
                console.log('FD',index,calls[index],cpu.getCycles()-t0);
                index++; t0=undefined;
            }
        }
""",1).replace(mark,mark+"""
    trace=true;
    await until('run kbench','KEND');
    trace=false;
    assert.equal(index,calls.length);
    await until('run proctest','\\nOK\\n');
    return null;
""",1)
Path(name+'.cjs').write_text(src)
import json
subprocess.run(['node',name+'.cjs','--console'],check=True,env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE=name+'.po',OPS=json.dumps(ops)))
