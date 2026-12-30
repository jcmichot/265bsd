"""Measure native PCC, verify BR32 on disk, then check real AUX execution."""
import os,sys,subprocess,tempfile,struct
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace(mark,mark+r"""
    async function check(cmd,expected){
        const start=cpu.getCycles();
        await until(cmd,'');
        const result=screen().split('# '+cmd+'\n').at(-1);
        console.log('CYCLES',nb,cpu.getCycles()-start,cmd,result);
        if(!result.includes(expected)||/ERROR|FAIL|ld:|cc:|pcc:/.test(result))throw Error(cmd);
    }
    if(process.env.PCC_REFERENCE){
        await check('cc -o tiny kr.c','OBJECT BYTES');
        await check('tiny','KROK');
        await until('cc -o huge big.c','pcc: array size');
        await check('fsck','FSCK OK');
        return null;
    }
    await check('cc -32 -o tiny kr.c','OBJECT BYTES');
    await check('tiny','KROK');
    await check('cc -o huge big.c','OBJECT BYTES');
    await check('huge','ARRAY OK');
    await check('cc -32 -o dyn dyn.c','OBJECT BYTES');
    await check('dyn','HEAP OK');
    await check('fsck','FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
""")
image = os.getenv('PCC_REFERENCE') or os.getenv('TEST_IMAGE','265bsd-02716.po')
disk=Volume(bytearray(Path(image).read_bytes()))
disk.file(2,'kr.c',Path('tests/kr-current/global.c').read_bytes(),0o100644)
disk.file(2,'big.c',b'''char a[12288];
main(){
    if (a[0] || a[12287]) return 1;
    a[12287]=42;
    a[0]=23;
    if (a[0]+a[12287]==65) puts80("ARRAY OK");
    return 0;
}
''',0o100644)
disk.file(2,'dyn.c',b'''#include <stdlib.h>
main(){
    char *p;
    p=malloc(12000);
    if(!p) return 1;
    p[11999]=38;
    p=realloc(p,13000);
    if(!p || p[11999]!=38) return 2;
    free(p);
    p=calloc(100,120);
    if(!p || p[11999]) return 3;
    free(p);
    puts80("HEAP OK");
    return 0;
}
''',0o100644)
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src)
    (w/'test.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=sys.argv[2],MB_SLOT='1',TIMER='2',INIT_TEST='1',IMAGE=str(w/'test.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
    if os.getenv("PCC_REFERENCE"): sys.exit(0)
    if os.getenv('PROFILE_DISK'):
        Path(os.environ['PROFILE_DISK']).write_bytes((w/'ready.po').read_bytes())
    ready=Volume(bytearray((w/'ready.po').read_bytes()))
    for name in ['tiny','huge','dyn']:
        raw=ready.bytes(ready.entries(2)[name])
        h=struct.unpack_from('<8H',raw)
        assert h[7]==1025 and raw[24:28]==b'BR32' and len(raw)==4112+h[6]
        print('BR32',name,len(raw))
