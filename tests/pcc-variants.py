"""Distinct probe messages identify which ABI actually ran."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
here = Path('tests/reloc-current').resolve()
src = Path('tests/test-apple2js.cjs').read_text()
mark = "await until('','Cards: last scan');"
assert mark in src
src = src.replace(mark,mark+r"""
    async function check(cmd,expected){
        await until(cmd,'');
        const result=screen().split('# '+cmd+'\n').at(-1);
        console.log(cmd,result);
        if(!result.includes(expected)||(!expected && result.trim()!=='# _'))throw Error(cmd);
    }
    const input=' /lib/crt0.o kr.o -lc';
    await check('cc -c kr.c','OBJECT BYTES');
    await check('ld -H 512 -S 256 -o s'+input,'');
    await check('s','KROK');
    await check('ld -R -o r'+input,'');
    await check('r','KROK');
    await check('ld -F /fx -o dual'+input,'');
    await check('dual','X80 OK');
    await check('/invoke /dual','KROK');
    await check('ld -H 8192 -o native'+input,'');
    await check('native','KROK');
    await check('ld -B /fx -o fail'+input,'bad BRK32');
    await check('ld -B /big -o small'+input,'');
    await check('small','KROK');
    await check('ld -H 8192 -B /big -o b'+input,'');
    await check('b','BRK32 OK');
    await check('ld -H 8192 -B /big -F /fx -o d'+input,'');
    await check('d','X80 OK');
    await check('/invoke /d','BRK32 OK');
    await check('fsck','FSCK OK');
    return null;
""")
disk=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
disk.file(2,'kr.c',Path('tests/kr-current/global.c').read_bytes(),0o100644)
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src)
    def run(*cmd):
        subprocess.run(cmd,check=True)
    run('ca65',here/'foreground.s','-o',w/'x.o')
    run('ld65','-t','none',w/'x.o','-o',w/'x')
    disk.file(2,'fx',image((w/'x').read_bytes(),4),0o101555)
    (w/'exec.c').write_bytes((here/'exec.c').read_bytes())
    run(sys.executable,'bin-src/mp/build.py','--banks','1','-o',w/'invoke',w/'exec.c',here/'pid.s')
    run(sys.executable,'bin-src/brk32/build.py','-o',w/'big',here/'large.c')
    for name in ['invoke','big']:
        disk.file(2,name,(w/name).read_bytes(),0o100555)
    (w/'test.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=sys.argv[2],MB_SLOT='1',TIMER='2',INIT_TEST='1',IMAGE=str(w/'test.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
