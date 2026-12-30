"""Native ld switches to BRK32 at the first byte above the budget."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume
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
    // 8 bytes of instructions plus BSS and 256 reserved stack bytes.
    for(const n of [6648,6649]){
        const tag=n===6648?'fit':'over';
        await check('as -o '+tag+'.o '+tag+'.s','OBJECT BYTES');
        await check('ld -B /big -o '+tag+' '+tag+'.o','');
        await check(tag,tag==='fit'?'Q':'BRK32 OK');
    }
    await check('fsck','FSCK OK');
    return null;
""")
disk=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
for name,size in [('fit',6648),('over',6649)]:
    asm=f'.text lda #81 jsr $0300 jmp $0306 .bss buf: .space {size}\n'
    disk.file(2,name+'.s',asm.encode(),0o100644)
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src)
    def run(*cmd):
        subprocess.run(cmd,check=True)
    run(sys.executable,'bin-src/brk32/build.py','-o',w/'big',here/'large.c')
    for name in ['big']:
        disk.file(2,name,(w/name).read_bytes(),0o100555)
    (w/'test.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=sys.argv[2],MB_SLOT='1',TIMER='2',INIT_TEST='1',IMAGE=str(w/'test.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
