"""Private SmartPort image, identical commands and files for each profile."""
from pathlib import Path
import sys, tempfile, subprocess, os, hashlib
sys.path.insert(0,'tools')
from installbin import Volume
image,banks,deps=sys.argv[1:]
v=Volume(bytearray(Path(image).read_bytes()))
payload=(b'abc xyz\n'*512)
v.file(2,'sample',payload,0o100644)
v.file(2,'binary',b'\0'*2048+b'BINARY TEST'+b'\0'*2037,0o100644)
for name in ['math.l','math.y']:
    v.file(2,name,Path('rootfs/usr/src/lang',name).read_bytes(),0o100644)
for name in 'cksum sum wc strings lex yacc'.split():
    print('SIZE',name,len(v.bytes(v.entries(v.entries(2)['bin'])[name])))
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
probe=r"""
    const cmds=['cksum sample','sum sample','wc sample','strings binary','lex math.l','yacc math.y'];
    for(const cmd of cmds){
        console.log('BEGIN',cmd);
        const t=cpu.getCycles();
        await until(cmd,'');
        const cycles=cpu.getCycles()-t;
        console.log('MEASURE',cmd.split(' ')[0],cycles,JSON.stringify(screen().split('# '+cmd+'\n').at(-1)));
    }
    fs.writeFileSync('after.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp)
    (p/'deps').symlink_to(Path(deps).resolve())
    (p/'disk.po').write_bytes(v.data)
    (p/'bench.cjs').write_text(src.replace(mark,mark+probe,1).replace('300000:80000','50000:80000'))
    subprocess.run(['node','bench.cjs','--console'],cwd=p,check=True,env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE='disk.po'))
    result=Volume(bytearray((p/'after.po').read_bytes()))
    for name in ['lex.yy.c','y.tab.c']:
        data=result.bytes(result.entries(2)[name])
        assert len(data)>100
        print('FILE',name,len(data),hashlib.sha256(data).hexdigest())
