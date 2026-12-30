"""Chronométrer les préfixes d'un transfert séquentiel V7, par BRK de 128 octets."""
from pathlib import Path
import json,os,subprocess,sys
sys.path.insert(0,'../tools')
from installbin import Volume
from aout import image
version,banks=sys.argv[1:]
base='prev5/bsd65.po' if version=='stage5' else 'out/bsd65.po'
disk=Volume(bytearray(Path(base).read_bytes()))
code=bytearray()
sites={}
def store(i,value):
    code.extend([0xa9,value,0x8d,i,0x9f])
def call(op,arg,expected,chunk=0):
    store(4,arg)
    sites[0x8000+len(code)]=[op,expected,chunk]
    code.extend([0,op,0xea])
for i,c in enumerate(b'/bulk4\0'):store(16+i,c)
# Three rounds of 192 chunks, distinct even on different sides of 64 KiB.
for op in (4,3):
    call(5,int(op==4),3)
    for group in range(3):
        # $82ff is inside the private guest, outside the code.
        code.extend([0x9c,0xff,0x82])
        loop=len(code)
        if op==4:
            code.extend([0xa2,127,0x8a,0x4d,0xff,0x82,0x49,group,0x9d,128,159,0xca,0x10,0xf4])
        store(5,128)
        call(op,3,128,group)
        code.extend([0xee,0xff,0x82,0xad,0xff,0x82,0xc9,192,0xd0])
        code.append((loop-len(code)-1)&255)
    call(6,3,0)
call(62,0,0)
for c in b'BULKPASS\n':code.extend([0xa9,c,0x20,0,3])
code.extend([0,1])
code.extend(bytes(768-len(code)))
disk.file(2,'bulk4test',image(bytes(code),0),0o100555)
name=f'w/deep-{version}-{banks}'
Path(name+'.po').write_bytes(disk.data)
src=Path('../tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace('    function step(){',"""
    const sites=JSON.parse(process.env.SITES);
    let watch=false,start,site,done,trial;
    function step(){
        if(watch){
            const pc=cpu.getPC();
            if(sites[pc] && cpu.read(pc)===0){
                site=pc;start=cpu.getCycles();
            }else if(site && pc===site+2 && cpu.read(pc)===0xea){
                const [op,expected,n]=sites[site];
                const elapsed=cpu.getCycles()-start;
                assert.equal(cpu.getState().a,expected,'op '+op+' chunk '+n);
                if(op===3)for(let i=0;i<128;i++)assert.equal(cpu.read(0x9f80+i),i^n^cpu.read(0x82ff));
                if(op===3||op===4)console.log('BLOCK',trial,op,n,elapsed);
                site=0;done++;
            }
        }
""",1).replace(mark,mark+"""
    for(trial=1;trial<=1;trial++){
        watch=true;done=0;
        await until('run bulk4test','BULKPASS');
        watch=false;
        assert.equal(done,1157);
    }
    return null;
""",1)
Path(name+'.cjs').write_text(src)
subprocess.run(['node',name+'.cjs','--console'],check=True,env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE=name+'.po',SITES=json.dumps(sites)))
