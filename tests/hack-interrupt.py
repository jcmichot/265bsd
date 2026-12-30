"""Inject real keyboard events during MP1 startup, then reuse the lease."""
from pathlib import Path
import tempfile,sys,os,subprocess

source=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
probe=r"""
    for(const delay of [6000000,24000000,32000000]){
        const before=cpu.getCycles();
        const frames=new Set();
        keys.push(...Buffer.from("hack -K\r"));
        while(cpu.getCycles()-before<delay){
            for(let i=0;i<1000;i++)step();
            await tick();
            const c=main.read(4,39);
            if([0xfc,0xaf,0xad,0xdc].includes(c))frames.add(c);
        }
        console.log('frames', [...frames], 'after',delay);
        assert.ok(frames.size>=3);
        // A faster warm launch can reach the game before a fixed deadline.
        if(delay<32000000)assert.ok(!screen().includes("welcome to hack!"), "already in play");
        keys.push(3);
        const pressed=cpu.getCycles();
        await until('', '');
        console.log('Ctrl-C to prompt',cpu.getCycles()-pressed,screen());
        assert.ok(!screen().includes('welcome to hack!'));
        assert.ok(!screen().includes('Hack needs'));
        assert.ok(!screen().includes('SWAP ERROR'));
        await until('echo RETURNED','RETURNED');
    }
    // Wait for the keyboard polling loop, independent of CPU speed.
    // The old fixed 32M deadline could fall in either loading or play.
    async function waitForInput() {
        const deadline=cpu.getCycles()+100000000;
        while(cpu.getCycles()<deadline){
            for(let i=0;i<2000;i++)step();
            // RTC->idle is set inside key(), unlike spinner polling.
            if(!keys.length && reads>100 && main.read(3,0x11)===1 &&
               screen().includes('Level 1') && screen().includes('Hp '))return;
            await tick();
        }
        throw Error('Game did not request input: '+screen());
    }
    for(const turns of [0,1,2]){
        keys.push(...Buffer.from('hack -K\r'));
        await waitForInput();
        if(turns){
            keys.push(46);
            if(turns===1)await waitForInput();
            else {
                // Interrupt computation after the command has been read.
                const end=cpu.getCycles()+300000;
                while(cpu.getCycles()<end)step();
                assert.equal(keys.length,0);
            }
        }
        assert.ok(screen().includes('Hp '));
        const start=cpu.getCycles();
        keys.push(3);
        await until('', '');
        console.log('Game Ctrl-C',turns,cpu.getCycles()-start,screen());
        assert.ok(!screen().includes('Level 1'));
        assert.ok(!screen().includes('SWAP ERROR'));
        await until('echo GAME_RETURNED','GAME_RETURNED');
    }
    await until('hack -s','Rank');
    await until('fsck','FSCK OK');
    return;
"""
assert mark in source
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(source.replace(mark,mark+probe,1))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=240,
        env=dict(os.environ,BANKS='64',TIMER='2',MB_SLOT='1',
                 IMAGE=str(Path('265bsd-02716.po').resolve()),INIT_TEST='1'))
