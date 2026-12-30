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
ops=[20,24,47,64,66,36,6]*21
probe=bytearray()
for op in ops:
    probe.extend([0xa9,255,0x8d,4,0x9f,0,op,0xea])
for ch in b'KEND\n':
    probe.extend([0xa9,ch,0x20,0,3])
probe.extend([0,1])
disk.file(2,'kbench',image(bytes(probe),0),0o100555)
name=f'w/{variant}{banks}'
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
            }else if((pc===0x26c1 || pc===0x7838 || pc===0xfa38) && t0!==undefined){
                ts=cpu.getCycles();
                const sp=cpu.getState().sp;
                stack=(sp+2)&255;
                ret=(cpu.read(256+((sp+1)&255))+256*cpu.read(256+stack)+1)&65535;
            }else if(pc===ret && cpu.getState().sp===stack){
                duration=cpu.getCycles()-ts;ret=-1;
            }else if(pc===target+2 && t0!==undefined && cpu.read(pc)===0xea){
                if(duration===undefined && [20,24,47,64,66,6].includes(calls[index]) && cpu.getCycles()-t0<500){
                    assert.equal(cpu.read(0x9f03),cpu.getState().a);duration=0;
                }
                assert.ok(duration!==undefined);
                console.log('BRK',index,calls[index],cpu.getCycles()-t0,duration,cpu.getState().a);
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
