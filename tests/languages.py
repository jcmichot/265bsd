"""Boot the released image and exercise its installed language examples."""
from pathlib import Path
import tempfile,subprocess,sys,os
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
probe=r"""
    async function check(cmd,expected){
        await until(cmd,'');
        const reply=screen().split(cmd+'\n').at(-1).split('\n').slice(0,-1).join('\n');
        console.log(cmd,'=>',reply);
        if(expected!==null)assert.ok(reply.includes(expected),cmd);
    }
    await check('cd /usr/src/lang',null);
    if(process.env.CASE==='scan'){
        await check('lex scan.l',null);
        await check('cc -o scanner lex.yy.c','OBJECT BYTES');
        await check('cat input | scanner','word abc\nnum 123');
    }else{
        await check("awk '$2 > 4 {print NR,$1,$2}' rows",'2 blue 7\n3 red 10');
        await check("cat rows | awk '{print $NF}'",'3\n7\n10');
        await check("awk '/^red/' rows",'red 3\nred 10');
        await check('awk -f sum.awk rows','start\n3 20 13');
        await check('awk -f bykey.awk rows','red 13\nblue 7');
        await check('lex math.l',null);
        await check('yacc -d math.y',null);
        await check('cat y.tab.h','#define NUMBER 257');
        await check('lex math.l','output exists');
        await check('cc -o math y.tab.c','OBJECT BYTES');
        await check('cat formula | math','answer 14');
        await check("echo '3*4+2' | math",'answer 14');
        await check("echo '1+2+3' | math",'answer 6');
    }
    await until('fsck','FSCK OK');
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=420,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(Path('265bsd-02716.po').resolve()),INIT_TEST='1'))
