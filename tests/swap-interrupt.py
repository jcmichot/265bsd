"""Inject Ctrl-C or a failed firmware completion during a real AUX0 handoff.

Run from the source root with python3 tests/swap-interrupt.py DEPS.
Each fault is injected on a separate private image in Apple2js.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

probe = r"""
    const scenario=process.env.SWAP_BREAK;
    const resetPC=cpu.getPC();
    const coldStart=new Error("ROM reset");
    let watch=false, injected=false, ret=-1, pairs=0, cloning=false;
    function step(){
        if(watch && !mmu.auxread){
            const pc=cpu.getPC();
            if(pc===0x8509 && cpu.read(0x68fb)===2) {
                pairs++;
                if(scenario==='ctrl' && !injected){
                    keys.push(3);
                    injected=true;
                }
            }
            if(pc===0x850f && cpu.read(0x68fb)===2)cloning=true;
            if(pc===0x880 && !injected && ret<0 && cpu.read(0x68fb)===2){
                const cmd=cpu.read(0x42);
                const block=cpu.read(0x46)+256*cpu.read(0x47);
                // The MAIN context uses the last 256 blocks. A guest
                // transfer uses a separate extent before that region.
                if((scenario==='fork' && cloning && cmd===2 && block>=65279) ||
                   (scenario==='peer' && pairs && cmd===1 && block<65279)){
                    const sp=cpu.getState().sp;
                    ret=1+cpu.read(0x100+((sp+1)&255))+
                        256*cpu.read(0x100+((sp+2)&255));
                }
            }
            if(pc===ret){
                // Simulate firmware returning carry set and I/O error.
                const state=cpu.getState();
                cpu.setState({...state,a:0x27,s:state.s|1});
                ret=-1;
                injected=true;
            }
            if(injected && pc===resetPC && scenario!=='ctrl')throw coldStart;
        }
"""
test = r"""
    watch=true;
    try {
        await until('br32','');
        assert.equal(scenario,'ctrl','unexpected shell return');
        assert.ok(injected && pairs);
        watch=false;
        await until('echo $?','\n130\n');
        await until('sysctl kern.textcheck','kern.textcheck: 0');
        await until('fsck','FSCK OK');
    }catch(error){
        if(error!==coldStart)throw error;
        assert.ok(injected && scenario!=='ctrl');
        assert.equal(cpu.read(0x68fb)===0 || scenario==='fork',true);
    }
    console.log("PASS swap interrupt",scenario,pairs);
    return null;
"""
source = Path('tests/test-apple2js.cjs').read_text()
boot = "await until('','Cards: last scan');"
assert boot in source and 'function step(){' in source
source = source.replace('function step(){', probe, 1).replace(boot, boot + test, 1)
with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(source)
    for scenario in sys.argv[2:] or ['ctrl', 'peer', 'fork']:
        (w/'private.po').write_bytes(Path('265bsd-02716.po').read_bytes())
        env = dict(os.environ, BANKS='1', TIMER='2', MB_SLOT='1',
                   IMAGE=str(w/'private.po'), INIT_TEST='1', SWAP_BREAK=scenario)
        subprocess.run(['node', 'boot.cjs', '--console'], cwd=w, env=env,
                       check=True, timeout=360)
