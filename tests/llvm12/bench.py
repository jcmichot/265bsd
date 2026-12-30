"""One private boot per tool profile. Timings include return to the prompt."""
from pathlib import Path
import sys,tempfile,subprocess,os,hashlib,json
sys.path.insert(0,'tools')
from installbin import Volume
image,banks,deps=sys.argv[1:4]
v=Volume(bytearray(Path(image).read_bytes()))
# Exactly 64 bytes per line. Alternating adjacent pairs for uniq.
k=int(sys.argv[4])
lines=((b'alpha'+b'x'*58+b'\n')*2+(b'gamma'+b'y'*58+b'\n')*2)*(k*4)
assert len(lines)==1024*k
fixtures={'rows':lines,'same':lines}
for name,data in fixtures.items():
    v.file(2,name,data,0o100644)
commands=['dd if=rows of=dup bs=512','awk END{print NR} rows','sed -n 1p rows','cmp rows same','grep -c alpha rows','fgrep -c alpha rows','wc rows','sum rows','cksum rows']
if len(sys.argv)>5:commands=sys.argv[5:]
for cmd in commands:
    n=cmd.split()[0]
    print('SIZE',n,len(v.bytes(v.entries(v.entries(2)['bin'])[n])))
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
probe=r"""
    for(const cmd of JSON.parse(process.env.COMMANDS)){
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
    (p/'bench.cjs').write_text(src.replace(mark,mark+probe,1).replace('300000:80000','900000:80000'))
    subprocess.run(['node','bench.cjs','--console'],cwd=p,check=True,env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE='disk.po',COMMANDS=json.dumps(commands)))
    result=Volume(bytearray((p/'after.po').read_bytes()))
    for name in ['dup','arch','touched']:
        if name not in result.entries(2):continue
        data=result.bytes(result.entries(2)[name])
        if name=='dup':assert data==lines
        if name=='arch':assert data[512:512+len(lines)]==lines
        print('FILE',name,len(data),hashlib.sha256(data).hexdigest())
