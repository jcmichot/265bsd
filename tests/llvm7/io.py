"""Chronométrer les appels V7, puis un fork suivi de exec et wait."""
from pathlib import Path
import json,os,subprocess,sys
sys.path.insert(0,'../tools')
from installbin import Volume
from aout import image
variant,banks=sys.argv[1:]
base={'stage5':'prev5/bsd65.po','cc':'../265bsd-02734.po','stage2':'prev/bsd65.po','mos':'out/bsd65.po'}[variant]
disk=Volume(bytearray(Path(base).read_bytes()))
code=bytearray()
sites={}
def store(addr,x):
    code.extend([0xa9,x,0x8d,addr,0x9f])
def path(name):
    for i,c in enumerate(name.encode()+b'\0'):store(16+i,c)
def call(op,label,arg=None,count=None):
    if arg is not None:store(4,arg)
    if count is not None:store(5,count)
    sites[0x8000+len(code)]=label
    code.extend([0,op,0xea])
path('/tmp/stage3test')
call(5,'create',1)
# Remplir 64 octets avec les valeurs 0 à 63.
code.extend([0xa2,63,0x8a,0x9d,128,159,0xca,0x10,0xf9])
call(4,'write64',3,64)
call(6,'closeW',3)
call(91,'stat',0,0)
call(5,'open',0)
call(3,'read64',3,64)
call(6,'closeR',3)
call(62,'unlink',0)
call(2,'fork')
code.extend([0xc9,0,0xf0,0])
branch=len(code)-1
call(7,'wait')
for c in b'IOPASS\n':code.extend([0xa9,c,0x20,0,3])
code.extend([0,1])
code[branch]=len(code)-branch-1
path('hello')
call(11,'exec')
code.extend([0,1])
disk.file(2,'iobench',image(bytes(code),0),0o100555)
name=f'w/io{variant}{banks}'
Path(name+'.po').write_bytes(disk.data)
src=Path('../tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
src=src.replace('    function step(){',"""
    const sites=JSON.parse(process.env.SITES);
    let swaps=0, origin={}, pending=null;
    let watch=false,start={},child,trial;
    function step(){
        if(watch){
            const pc=cpu.getPC(), now=cpu.getCycles();
            if(pending && pc===pending.ret && cpu.getState().sp===pending.sp){
                console.log('SWAP',trial,pending.op,pending.task,now-pending.time);
                pending=null;
            }
            if(pc===Number(process.env.SWAP)){
                const {sp,a}=cpu.getState();
                const lo=cpu.read(256+((sp+1)&255)), hi=cpu.read(256+((sp+2)&255));
                const stack=cpu.read(128)+256*cpu.read(129);
                assert.equal(pending,null);
                pending={ret:(1+lo+256*hi)&65535,sp:(sp+2)&255,task:a,op:cpu.read(stack),time:now};
                swaps++;
            }
            if(sites[pc] && cpu.read(pc)===0){
                start[sites[pc]]=now;
                origin[sites[pc]]=swaps;
            }
            let name=sites[pc-2];
            if(pc===0x8000 && start.exec!==undefined)name='exec';
            if(name && start[name]!==undefined){
                const a=cpu.getState().a;
                console.log('IO',trial,(name==='fork' && !a)?'forkChild':name,now-start[name],a,swaps-origin[name]);
                if(name==='read64'){
                    for(let i=0;i<64;i++)assert.equal(cpu.read(0x9f80+i),i);
                }
                if(name==='fork' && !a)name='child';
                if(name==='fork')child=a;
                if(name==='wait')assert.equal(a,child);
                if(name==='stat')assert.equal(cpu.read(0x9f8e),64);
                delete start[name];
            }
        }
""",1).replace(mark,mark+"""
    for(trial=1;trial<=5;trial++){
        start={};watch=true;
        await until('run iobench','IOPASS');
        watch=false;
        assert.ok(screen().includes('HELLO FROM DISK'));
    }
    return null;
""",1)
Path(name+'.cjs').write_text(src)
subprocess.run(['node',name+'.cjs','--console'],check=True,env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE=name+'.po',SITES=json.dumps(sites),SWAP=str(int(next(l.split()[1] for l in Path('prev5/labels' if variant=='stage5' else 'out/labels').read_text().splitlines() if l.endswith(' ._swap')),16) if variant!="cc" else 0xbe8d)))
