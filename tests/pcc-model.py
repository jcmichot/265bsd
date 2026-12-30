"""Measure guest PCC and ld on fresh, private images without CPU shortcuts."""
from pathlib import Path
import tempfile, os, sys, subprocess
sys.path.insert(0,'tools')
from installbin import Volume
src = Path('tests/test-apple2js.cjs').read_text()
mark = "await until('','Cards: last scan');"
assert mark in src
src = src.replace(mark,mark+r"""
    async function measure(cmd,expected){
        const start=cpu.getCycles();
        await until(cmd,expected);
        const result=screen().split('# '+cmd+'\n').at(-1);
        if(/(ld|cc|as|pcc):|ERROR|KRFAIL/.test(result)) throw Error(result);
        console.log('CYCLES',nb,cpu.getCycles()-start,cmd);
    }
    await measure('cc -o check kr.c','OBJECT BYTES');
    await measure('check','\nKROK\n');
    await measure('cc -c kr.c','OBJECT BYTES');
    await measure('ld -o linked /lib/crt0.o kr.o -lc','');
    await measure('linked','\nKROK\n');
    await until('fsck','FSCK OK');
    return null;
""")
disk=Volume(bytearray(Path(sys.argv[2]).read_bytes()))
disk.file(2,'kr.c',Path('tests/kr-current/global.c').read_bytes(),0o100644)
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (root/'boot.cjs').write_text(src)
    (root/'test.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=sys.argv[3],MB_SLOT='1',TIMER='2',INIT_TEST='1',IMAGE=str(root/'test.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=root,env=env,check=True)
