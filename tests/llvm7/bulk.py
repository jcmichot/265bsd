"""Chronométrer les préfixes d'un transfert séquentiel V7, par BRK de 128 octets."""
from pathlib import Path
import json,os,subprocess,sys
sys.path.insert(0,'../tools')
from installbin import Volume
from aout import image
version,banks=sys.argv[1:]
base='prev/bsd65.po' if version=='stage3' else 'out/bsd65.po'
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
call(5,1,3)
for chunk in range(48):
    # Le motif varie selon le numéro du BRK et la position dans le bloc.
    code.extend([0xa2,127,0x8a,0x49,chunk,0x9d,128,159,0xca,0x10,0xf7])
    store(5,128)
    call(4,3,128,chunk)
call(6,3,0)
call(5,0,3)
for chunk in range(48):
    store(5,128)
    call(3,3,128,chunk)
call(6,3,0)
call(62,0,0)
for c in b'BULKPASS\n':code.extend([0xa9,c,0x20,0,3])
code.extend([0,1])
disk.file(2,'bulk4test',image(bytes(code),0),0o100555)
name=f'w/bulk-{version}-{banks}'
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
                if(op===3)for(let i=0;i<128;i++)assert.equal(cpu.read(0x9f80+i),i^n);
                if(op===3||op===4)console.log('BLOCK',trial,op,n,elapsed);
                site=0;done++;
            }
        }
""",1).replace(mark,mark+"""
    for(trial=1;trial<=3;trial++){
        watch=true;done=0;
        await until('run bulk4test','BULKPASS');
        watch=false;
        assert.equal(done,Object.keys(sites).length);
    }
    return null;
""",1)
Path(name+'.cjs').write_text(src)
subprocess.run(['node',name+'.cjs','--console'],check=True,env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE=name+'.po',SITES=json.dumps(sites)))
