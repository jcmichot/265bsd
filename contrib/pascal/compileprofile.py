"""Measure intervals between native pass entries and physical disk I/O."""
from pathlib import Path
import json
import os
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root / 'tools'))
from installbin import Volume

deps, banks, filename = sys.argv[1:4]
names = sys.argv[4:] or ['hello','matrix']
disk = Volume(Path(filename).read_bytes())
signatures = {}
for directory in ('bin','lib'):
    for name,i in disk.entries(disk.entries(2)[directory]).items():
        if name.startswith(('pas','pcc','c2')) or name in ('pc','as','ld','make','mkdir','rmdir','echo','cc'):
            data=disk.bytes(i)
            if len(data)>80 and data[:2]==b'\x07\x01':
                base=int.from_bytes(data[10:12],'little')
                if base in (0x7000,0x8000):
                    signatures[str(base)+':'+data[16:80].hex()]=name
script=(root/'tests/test-apple2js.cjs').read_text()
boot="else await until('','Cards: last scan');"
hook=r"""
    const passNames=SIGNATURES;
    let activePass='',prev=0,rd=0,wr=0;
    function boundary(next){
        if(activePass) console.log('PROFILE',activePass,cpu.getCycles()-prev,diskReads-rd,diskWrites-wr);
        activePass=next;prev=cpu.getCycles();rd=diskReads;wr=diskWrites;
    }
    function step(){
        const entryPC=cpu.getPC();
        if(activePass && (entryPC===32768||entryPC===28672)){
            let bytes=[];
            for(let j=0;j<64;j++)bytes.push(cpu.read(entryPC+j));
            const key=entryPC+':'+Buffer.from(bytes).toString('hex');
            if(passNames[key]) boundary(passNames[key]);
        }
""".replace('SIGNATURES',json.dumps(signatures))
probe=r"""
    await until('cd /usr/local/pascal','');
    for(const n of CASES){
        console.log('CASE',n);
        boundary('launch');
        await until('pc -o /p'+n+' '+n+'.p','PC DRIVER OK');
        boundary('');
    }
    await until('fsck','FSCK OK');
    return null;
""".replace('CASES',json.dumps(names))
script=script.replace('function step(){',hook).replace(boot,boot+probe).replace("if(quick==='bench'){","if(true){",1)
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(deps).resolve())
    (folder/'runner.cjs').write_text(script)
    (folder/'private.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=banks,TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(folder/'private.po'))
    subprocess.run(['node','runner.cjs','--console'],cwd=folder,env=env,check=True)
