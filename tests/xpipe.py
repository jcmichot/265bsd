"""Check shell pipes and command captures with private X80 test images.

Usage: python3 tests/xpipe.py DEPS AUX_BANKS IMAGE [--baseline]
Use --baseline on 0.27.14 to require classic success and extended refusal.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, 'tools')
from aout import image
from installbin import Volume

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('deps',type=Path)
parser.add_argument('banks')
parser.add_argument('disk',type=Path)
parser.add_argument('--baseline', action='store_true')
parser.add_argument('--stress',action='store_true',help='check both 95-block spools at capacity')
args=parser.parse_args()

checks=r"""
    // Read only the current reply, never a previous success on the same screen.
    async function check(cmd, expected) {
        const before=cpu.getCycles();
        await until(cmd,'');
        const lines=screen().split('\n');
        const index=lines.findLastIndex(s=>s==='# '+cmd || s==='bash$ '+cmd);
        assert.ok(index>=0,cmd+' missing from screen\n'+screen());
        const response=lines.slice(index+1,-1).join('\n').trim();
        console.log(cmd,cpu.getCycles()-before,JSON.stringify(response));
        if(expected instanceof RegExp)assert.match(response,expected,cmd);
        else if(expected!==null)assert.equal(response,expected,cmd);
    }
    for(const shell of ['sh','bash']){
        if(shell==='bash')await check('bash',null);
        assert.ok(screen().endsWith(shell==='bash'?'bash$ _':'# _'));
        await check('xs w 1553 | xs r 1553 | xs x 1553','VERIFIED');
        await check('echo start-$(xs t)-end','start-first second-end');
        await check('xp s','IDLE');
        const baseline=process.env.XPIPE_BASELINE==='1';
        await check('xp w 256 | xs v 256',baseline?'':'VERIFIED');
        await check('xs w 767 | xp v 767',baseline?'':'VERIFIED');
        await check('echo start-$(xp t)-end',baseline?'start--end':'start-first second-end');
        if(!baseline){
            await check('echo words | xp l','WORDS OK');
            await check('xp w 768 | xp v 768','VERIFIED');
            await check('xp w 769 | xp v 769','VERIFIED');
            await check('xp w 1553 | xp r 1553 | xp x 1553','VERIFIED');
            await check('xs w 2049 | xp r 2049 | xs x 2049','VERIFIED');
            if(process.env.XPIPE_STRESS==='1' && shell==='sh'){
                await check('xp w 48896 | xp r 48896 | xp x 48896','VERIFIED');
                await check('xp w 48897 | xp v 48897',/cannot make pipe/);
                await check('xp w 769 | xp v 769','VERIFIED');
            }
            await check('echo before-`xp t`-after','before-first second-after');
            await check('xp a $(xp c 128)','ARG OK');
            await check('xp w 513 | xp v 513 > /tmp/checked','');
            await check('cat /tmp/checked','VERIFIED');
        }
        await check('xp s','IDLE');
        await check('xs s','IDLE');
    }
    await check('exit',null);
    assert.ok(screen().endsWith('# _'));
    await check('fsck','FSCK OK');
    console.log("PASS");
    return null;
"""

source=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in source
disk=Volume(bytearray(args.disk.read_bytes()))
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(args.deps.resolve())
    (w/'boot.cjs').write_text(source.replace(mark,mark+checks))
    objects=[]
    for src in ['x80/start.s','x80/lib.c','tests/xpipe.c']:
        local=w/Path(src).name
        local.write_bytes(Path(src).read_bytes())
        obj=local.with_suffix('.o')
        subprocess.run(['cl65','-t','none','--cpu','65c02','-Os','-I','x80',
                        '-D','BSD65_SOURCE_TREE','-c','-o',obj,local],check=True)
        objects.append(obj)
    for name,cfg,origin in [('xs','x',0x8000),('xp','x20',0x7000)]:
        subprocess.run(['ld65','-C',f'x80/{cfg}.cfg','-o',w/'app',*objects,'none.lib'],check=True)
        disk.file(10,name,image((w/'app').read_bytes(),4,entry=origin),0o101555)
    (w/'private.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=args.banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',
             XPIPE_STRESS='1' if args.stress else '0',XPIPE_BASELINE='1' if args.baseline else '0',IMAGE=str(w/'private.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
