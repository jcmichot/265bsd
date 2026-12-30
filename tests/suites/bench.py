"""One private boot per toolchain, input, and memory size."""
import os,sys,subprocess,tempfile,json
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume
deps,banks,image,suite=sys.argv[1:]
cases={
 'arec':('cc -ansi -o trial arec.c','OBJECT BYTES','ANSI42','arec.c',Path('suites/arec.c').read_bytes()),
 'kr':('cc -o trial rec.c','OBJECT BYTES','16 42 kernel','rec.c',Path('pcc65/record.c').read_bytes()),
 'ansi':('cc -ansi -o trial typed.c','OBJECT BYTES','KROK','typed.c',Path('ports/ansi/tests/typed.c').read_bytes()),
 'pas':('pc -o trial hello.p','PC DRIVER OK','Result = ','hello.p',Path('ports/pascal/examples/hello.p').read_bytes()),
 'f77':('f77 -x80 demo.f trial','F77 DRIVER OK','42','demo.f',b'      PROGRAM DEMO\n      INTEGER I\n      I=6*7\n      PRINT *,I\n      END\n')}
cmd,ok,expected,name,data=cases[suite]
disk=Volume(bytearray(Path(image).read_bytes()))
disk.file(2,name,data,0o100644)
source=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
probe=r"""
    const [cmd,ok,expected]=JSON.parse(process.env.CASE);
    const begin=cpu.getCycles();
    await until(cmd,'');
    const end=cpu.getCycles();
    console.log(screen());
    assert.ok(screen().includes(ok));
    await until('trial','');
    const done=cpu.getCycles();
    const result=screen().split('# trial\n').at(-1);
    console.log(result);
    assert.ok(result.includes(expected));
    if(expected==='Result = ')assert.ok(result.includes('42'));
    console.log('RESULT',end-begin,done-end);
    fs.writeFileSync('after.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
# Identify code at entry by its first 256 bytes. Volatile command strings
# may already have been overwritten when the next overlay starts.
signatures={}
for directory in ['lib','bin']:
    for name,ino in disk.entries(disk.entries(2)[directory]).items():
        if name.startswith('.') or disk.size(ino)<272:continue
        blob=disk.bytes(ino)
        if blob[:2]!=b'\x07\x01' or blob[14]!=4:continue
        signatures.setdefault(blob[16:272].hex(),[]).append(name)
trace="""
 if ((pc===0x8000 || pc===0x7000) && cpu.read(pc)===0x4c) {
   const bytes=Buffer.alloc(256);
   for(let j=0;j<256;j++)bytes[j]=cpu.read(pc+j);
   const id=signatures[bytes.toString('hex')];
   if(id)console.log('PASS',id.join('|'),cpu.getCycles());
 }
"""
source=source.replace('const seen=new Set();','const signatures='+json.dumps(signatures)+'; const seen=new Set();')
source=source.replace('const pc=cpu.getPC();','const pc=cpu.getPC();'+trace,1)
assert mark in source
with tempfile.TemporaryDirectory() as work:
 p=Path(work)
 (p/'deps').symlink_to(Path(deps).resolve())
 (p/'private.po').write_bytes(disk.data)
 (p/'boot.cjs').write_text(source.replace('300000:80000','60000:80000').replace(mark,mark+probe,1))
 env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',CASE=json.dumps([cmd,ok,expected]),IMAGE=str(p/'private.po'))
 subprocess.run(['node','boot.cjs','--console'],cwd=p,env=env,check=True)
 # Hash the actual guest binary after execution, outside the timed interval.
 import hashlib
 result=Volume(bytearray((p/'after.po').read_bytes()))
 binary=result.bytes(result.entries(2)['trial'])
 print('OUTPUT',len(binary),hashlib.sha256(binary).hexdigest())
