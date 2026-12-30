"""Measure whole console commands, including parsing and prompt redraw."""
import os, subprocess, sys, tempfile
from pathlib import Path

deps, image, user = sys.argv[1:]
harness = Path('tests/test-apple2js.cjs').read_text()
mark = "    if(quick==='readonly'||quick==='discard'||process.env.PHASOR_MODE)await until"
assert mark in harness
probe = r"""
    const user=process.env.TEST_USER, ps=user==='root'?'# _':'$ _';
    async function prompt(line,end) {
        reads=0;
        if(line!==null) keys.push(...Buffer.from(line+'\r'));
        const start=cpu.getCycles();
        for(let i=0;i<80000;i++){
            for(let j=0;j<1000;j++){
                if(!active && [0xc000+256*drive,0x801,0x1000].includes(cpu.getPC()))active=true;
                step();
            }
            if(reads>3 && !keys.length && screen().endsWith(end))return cpu.getCycles()-start;
            await tick();
        }
        throw Error(screen());
    }
    await prompt(null,'login:');
    await prompt(user,'Password:');
    await prompt(user,ps);
    for(const [command,target] of [['echo TEST','TEST'],['cat /etc/motd','Welcome'],['uname -v','2.65BSD 0.27.']]){
        const cycles=[];
        for(let i=0;i<4;i++){
            cycles.push(await prompt(command,ps));
            const reply=screen().split(command+'\n').at(-1);
            assert.ok(reply.includes(target),screen());
        }
        console.log('SAMPLE',JSON.stringify([command,cycles]));
    }
    if(process.env.CACHE_TEST){
        await prompt('echo HIDDEN >/root/proof',ps);
        await prompt('chmod 755 /root',ps);
        await prompt('cat /root/proof',ps);
        assert.ok(screen().split('cat /root/proof\n').at(-1).includes('HIDDEN'));
        await prompt('chmod 700 /root',ps);
        await prompt('cat /root/proof',ps);
        await prompt('su demo','Password:');
        await prompt('demo','$ _');
        await prompt('cat /root/proof','$ _');
        const reply=screen().split('cat /root/proof\n').at(-1);
        assert.ok(!reply.includes('HIDDEN')&&reply.includes('NO FILE'),screen());
        console.log('PASS chmod and su');
    }
    return;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(deps).resolve())
    (folder/'boot.cjs').write_text(harness.replace(mark,probe+mark))
    env=dict(os.environ,BANKS='1',TIMER='0',MB_SLOT='0',INIT_TEST='1',
             TEST_USER=user,IMAGE=str(Path(image).resolve()),NO_AUTOLOGIN='1')
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,env=env,check=True)
