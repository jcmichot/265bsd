"""Profile whole commands, counting cycles and actual calls to the disk ROM."""
import os, sys, tempfile, subprocess, shutil
from pathlib import Path
# The command test uses the same prompt boundary on both images. Only
# the first boot is cold. All commands run in the stated order.
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace('function step(){',r"""
    let count=false, pages=new Float64Array(256), reads77=0, writes77=0, copies=0;
    function step(){
""").replace('                cpu.step();',r"""
                const ip77=cpu.getPC(), start77=cpu.getCycles();
                if(count && ip77===0x880 && !mmu.auxread){
                    if(cpu.read(0x42)===1)reads77++;
                    if(cpu.read(0x42)===2)writes77++;
                }
                if(count && ip77===0xd040)copies++;
                cpu.step();
                if(count)pages[ip77>>>8]+=cpu.getCycles()-start77;
""",1)
src=src.replace(mark,mark+r"""
    for(const [cmd,want] of [['/bin/echo HELLO','HELLO'],['/bin/basename /foo/name','name'],
        ['/bin/expr 42 + 7','49'],['tiny','KROK'],['huge','ARRAY OK'],['dyn','HEAP OK'],
        ['echo ONE TWO | wc','1 2 8']]){
        reads77=writes77=copies=0;
        pages.fill(0);
        const start=cpu.getCycles();
        count=true;
        await until(cmd,'\n'+want+'\n');
        count=false;
        const cycles=cpu.getCycles()-start;
        const hot=Array.from(pages,(c,i)=>[i.toString(16),c]).sort((a,b)=>b[1]-a[1]).slice(0,10);
        console.log('LOAD',JSON.stringify({cmd,cycles,reads:reads77,writes:writes77,copies,hot}));
    }
    return null;
""")
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src)
    shutil.copyfile(sys.argv[2],w/'private.po')
    subprocess.run(['node','boot.cjs','--console'],cwd=w,check=True,timeout=900,
        env=dict(os.environ,BANKS=sys.argv[3],TIMER='2',MB_SLOT='1',
                 IMAGE=str(w/'private.po'),INIT_TEST='1'))
