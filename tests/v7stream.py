"""Check the destination of every 512-byte streaming read in an executable load."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

deps,banks,image,labels=sys.argv[1:]
symbols={v[2]:int(v[1],16) for v in map(str.split,Path(labels).read_text().splitlines())}
hook=r"""
    let request=null, directHits=0, verified=0;
    function wordAt(p){return cpu.read(p)+256*cpu.read(p+1);}
    function step(){
        const pc=cpu.getPC();
        if(pc===STREAM){
            const {a,x,sp:s}=cpu.getState();
            request={dest:a+256*x,block:wordAt(wordAt(STACK)),ret:wordAt(257+s)+1};
        }
        if(request && pc===AUX) directHits++;
        if(request && pc===request.ret){
            assert.equal(cpu.getState().a,1);
            for(let i=0;i<512;i++){
                assert.equal(cpu.read(request.dest+i),initial[512*request.block+i],
                             'V7 stream block '+request.block+' byte '+i);
            }
            verified++;
            request=null;
        }
"""
hook=hook.replace('STREAM',str(symbols['._streamRead'])).replace('STACK',str(symbols['.sp'])).replace('AUX',str(symbols['._auxblock']))
probe=r"""
    await until('/bin/wc /bin/dd','');
    await until('/bin/dd if=/etc/motd of=/etc/check bs=512','0+1 records out');
    await until('/bin/cat /etc/check','Welcome to 2.65BSD');
    console.log('verified sectors',verified,'direct AUX hits',directHits);
    assert.ok(verified>0 && directHits>0);
    return null;
"""
script=Path('tests/test-apple2js.cjs').read_text()
boot="else await until('','Cards: last scan');"
assert script.count(boot)==script.count('function step(){')==1
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(deps).resolve())
    (folder/'boot.cjs').write_text(script.replace(boot,boot+probe).replace('function step(){',hook))
    (folder/'private.po').write_bytes(Path(image).read_bytes())
    env=dict(os.environ,BANKS=banks,TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(folder/'private.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,env=env,check=True,timeout=300)
