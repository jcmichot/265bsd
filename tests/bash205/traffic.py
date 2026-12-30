"""Measure accepted keys in one interactive session on an unmodified boot disk."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

src=Path('tests/test-apple2js.cjs').read_text()
src=src.replace("bankSwitches++;bank=v%nb;", "if(bank!==v%nb)bankSwitches++;bank=v%nb;")
src=src.replace("if(quick==='bench'){", "if(true){",1)
mark="await until('','Cards: last scan');"
probe=r"""
    const cmds=process.env.NORC ?
      ['/bin/bash-2.05b --norc -i','echo GNU65','echo GNU66','echo GNU67','exit','echo END'] :
      ['/bin/bash-2.05b -i','echo','echo','echo','echo GNU65','exit','echo END'];
    for(let session=0;session<2;session++){
        console.log('SESSION',session);
        keyFirst=true;
        keyPrev=cpu.getCycles();
        const switches=bankSwitches, readsBefore=diskReads;
        capture=true;
        keys.push(...Buffer.from(cmds.join('\r')+'\r'));
        await until('', 'END');
        console.log('SELECTOR_CHANGES',bankSwitches-switches,'DISK_READS',diskReads-readsBefore);
        capture=false;
        const result=screen();
        assert.ok(result.includes('2.05b# echo GNU65\nGNU65\n'));
        assert.ok(result.includes('2.05b# exit\nexit\n# echo END'));
    }
    await until('fsck','FSCK OK');
    return;
"""
# C000 reads also occur while Bash is busy. Time only consumed keys,
# from the return key to acknowledgement of the first following key.
observe=r"""
    if(capture && keys.length){
        if(keyFirst){
            console.log("BEGIN",cpu.getCycles(),cpu.getCycles()-keyPrev,bankSwitches,auxTraffic,screen().split('\n').slice(-2));
        }
        keyFirst=keys[0]===13;
        if(keyFirst){
            keyPrev=cpu.getCycles();
            console.log("CR",keyLine,keyPrev,bankSwitches,auxTraffic);
            keyLine="";
        }else keyLine+=String.fromCharCode(keys[0]);
    }
    keys.shift(); reads=0;
"""
assert mark in src and 'keys.shift(); reads=0;' in src
src=src.replace('let bank=0;', 'let bank=0,capture=false,keyLine="",keyFirst=true,keyPrev=0;')
src=src.replace('keys.shift(); reads=0;',observe).replace('300000:80000','1200000:80000')
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=900,
        env=dict(os.environ,BANKS='64',TIMER='2',MB_SLOT='1',
                 IMAGE=str(Path(sys.argv[2]).resolve()),INIT_TEST='1'))
