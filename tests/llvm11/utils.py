"""One private boot per tool profile. Timings include return to the prompt."""
from pathlib import Path
import sys,tempfile,subprocess,os,hashlib,json
sys.path.insert(0,'tools')
from installbin import Volume
image,banks,deps=sys.argv[1:4]
v=Volume(bytearray(Path(image).read_bytes()))
lines=b'zeta 2\n'*16+b'alpha 1\n'*16+b'beta 3\n'*16
fixtures={'rows':lines,'same':lines,'small':b'alpha\nbeta\nalpha\n','mk':b'all: rows\n\techo BUILT\n'}
for name,data in fixtures.items():
    v.file(2,name,data,0o100644)
commands=['grep -c alpha rows','fgrep -c alpha rows','sort -u rows','uniq -c rows',
          'cmp rows same','dd if=rows of=dup bs=128','tar cf arch rows','find rows -print',
          'make -n -f mk all','awk END{print NR} rows','sed s/alpha/gamma/g small']
if len(sys.argv)>4:commands=sys.argv[4:]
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
    (p/'bench.cjs').write_text(src.replace(mark,mark+probe,1).replace('300000:80000','30000:80000'))
    subprocess.run(['node','bench.cjs','--console'],cwd=p,check=True,env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE='disk.po',COMMANDS=json.dumps(commands)))
    result=Volume(bytearray((p/'after.po').read_bytes()))
    for name in ['dup','arch','touched']:
        if name not in result.entries(2):continue
        data=result.bytes(result.entries(2)[name])
        if name=='dup':assert data==lines
        if name=='arch':assert data[512:512+len(lines)]==lines
        print('FILE',name,len(data),hashlib.sha256(data).hexdigest())
