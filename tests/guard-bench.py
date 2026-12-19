"""Measure the same PCC program on two kernels using emulated CPU cycles."""
from pathlib import Path
import tempfile,subprocess,sys,os
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace(mark,mark+"""
    if(process.env.COMPILE){
        await until('cc -o check check.c','OBJECT BYTES');
        fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    }else{
        await until('mem',nb+' AUX BANKS');
        for(let trial=1;trial<=5;trial++){
            console.log('trial',trial);
            globalThis.timing=[];
            const startClock=cpu.getCycles();
            await until('check','heap passed');
            console.log('whole command',cpu.getCycles()-startClock);
            assert.equal(timing.length,20);
            for(let op=0;op<6;op++){
                const t=timing.filter(r=>r[0]===op).map(r=>r[1]);
                console.log('cycles',op,t.join(','));
            }
            console.log('sum',timing.reduce((s,r)=>s+r[1],0));
        }
    }
    return null;
""").replace('                step();','''
                if(globalThis.timing && pc===0x820){
                    globalThis.beginHeap=cpu.getCycles();
                    globalThis.operation=cpu.read(0x9f04);
                }
                if(globalThis.beginHeap && pc>=0x8000 && pc<0x9d00){
                    timing.push([operation,cpu.getCycles()-beginHeap]);
                    globalThis.beginHeap=0;
                }
                step();''',1)
fixture='heap'
if os.getenv('EXTENDED'):
    fixture='large'
    src=(src.replace('heap passed','large passed')
            .replace('timing.length,20','timing.length,22')
            .replace('op=0;op<6','op=6;op<11'))
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (root/'boot.cjs').write_text(src)
    for image in sys.argv[2:]:
        print('IMAGE',image,flush=True)
        v=Volume(bytearray(Path(image).read_bytes()))
        v.file(2,'check.c',Path('tests/memory-current/'+fixture+'.c').read_bytes(),0o100644)
        (root/'test.po').write_bytes(v.data)
        for nb in (0,1,64):
            env=dict(os.environ,BANKS=str(nb or 64),TIMER='2',MB_SLOT='1',INIT_TEST='1',
                     COMPILE='' if nb else 'yes',IMAGE=str(root/('ready.po' if nb else 'test.po')))
            subprocess.run(['node','boot.cjs','--console'],cwd=root,env=env,check=True,timeout=240)
