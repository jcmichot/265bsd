"""Profile real shell workloads from a private boot of the matching image.

Usage: python3 tests/v7cycles.py DEPS BANKS IMAGE LABELS REPORT [irq]
Obtain LABELS with PROFILE_DIR set when rebuilding the corresponding image.
"""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, 'tools')
from rebuild_v7lib import Volume, read_file

# Track the caller's hardware return address and stack depth. These are
# inclusive intervals, so adding nested totals would count cycles twice.
HOOK = r"""
    const probes=LABELS;
    let v7frames=[], v7samples={}, profiling=false;
    function step(){
        if(profiling){
            const pc=cpu.getPC();
            while(v7frames.length && v7frames.at(-1).ret===pc &&
                  ((cpu.getState().sp-2)&255)===v7frames.at(-1).sp){
                const item=v7frames.pop();
                const row=v7samples[item.name]??=[0,0];
                row[0]++;
                row[1]+=cpu.getCycles()-item.t;
            }
            if(probes[pc]){
                const sp=cpu.getState().sp;
                const ret=1+cpu.read(257+sp)+256*cpu.read(258+sp);
                v7frames.push({sp,ret,name:probes[pc],t:cpu.getCycles()});
            }
        }
"""
PROBE = r"""
    const results=[];
    for(const c of [
        '/bin/echo HELLO',
        '/bin/cat /etc/motd',
        '/bin/wc /usr/local/265BSD/README.TXT',
        '/bin/cp /etc/motd /etc/sample',
        '/bin/cat /etc/sample',
        '/bin/wc /usr/local/265BSD/README.TXT',
        '/bin/dd if=/usr/local/265BSD/README.TXT of=/etc/ddcopy bs=512',
        '/bin/dd if=/etc/ddcopy of=/etc/large bs=2048',
        '/bin/cmp /etc/large /usr/local/265BSD/README.TXT',
        '/bin/dd if=/etc/motd of=/etc/ddcopy bs=512',
        '/bin/cat /etc/ddcopy'
    ]){
        const begin=cpu.getCycles();
        v7samples={};v7frames=[];profiling=true;
        await until(c,'');
        profiling=false;
        const output=screen().split('# '+c+'\n').at(-1).trim();
        assert.equal(v7frames.length,0,c);
        results.push({cmd:c,cycles:cpu.getCycles()-begin,v7samples,output});
        console.log(c,results.at(-1).cycles,JSON.stringify(output));
    }
    await until('fsck','FSCK OK');
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    fs.writeFileSync('runs.json',JSON.stringify(results));
    return null;
"""

deps, banks, image, labels, report = sys.argv[1:6]
irq = len(sys.argv)>6 and sys.argv[6]=='irq'
names = 'inode nodeRead executable io emit execute auxblock streamRead inodeAddress'.split()
points = {int(line.split()[1],16):line.split()[2][2:]
          for line in Path(labels).read_text().splitlines() if line.split()[2][2:] in names}
script = Path('tests/test-apple2js.cjs').read_text()
boot = "else await until('','Cards: last scan');"
assert script.count(boot)==script.count('function step(){')==1
script = script.replace(boot,boot+PROBE).replace('function step(){',HOOK.replace('LABELS',json.dumps(points)))
disk = Path(image).read_bytes()
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(deps).resolve())
    (folder/'boot.cjs').write_text(script)
    (folder/'private.po').write_bytes(disk)
    env=dict(os.environ,BANKS=banks,TIMER='2' if irq else '0',MB_SLOT='1' if irq else '0',
             INIT_TEST='1',IMAGE=str(folder/'private.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,env=env,check=True,timeout=600)
    runs=json.loads((folder/'runs.json').read_text())
    after=Volume((folder/'post.po').read_bytes())
original=Volume(disk)
for name,source in [('sample','/etc/motd'),('ddcopy','/etc/motd'),('large','/usr/local/265BSD/README.TXT')]:
    assert read_file(after,'/etc/'+name)==read_file(original,source),name
assert runs[1]['output']==runs[4]['output']==runs[-1]['output']
result=dict(sha256=hashlib.sha256(disk).hexdigest(),kib=(int(banks)+1)*64,irq=irq,runs=runs)
Path(report).write_text(json.dumps(result,indent=2)+'\n')
