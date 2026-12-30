"""Build or profile scheduled PCC commands on a private Apple2js disk."""
import os, sys, json, tempfile, subprocess
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume

names=['dirname','basename','echo']
probe=r"""
    const cmds=JSON.parse(process.env.COMMANDS);
    for(const cmd of cmds){
        startCycle=0; bodyCycles=0;
        const t=cpu.getCycles();
        await until(cmd,cmd==='fsck'?'FSCK OK':'');
        const result=screen().split('# '+cmd+'\n').at(-1).trim();
        console.log(JSON.stringify([cmd,cpu.getCycles()-t,result,bodyCycles]));
    }
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
deps,banks,image,mode=sys.argv[1:]
disk=Volume(bytearray(Path(image).read_bytes()))
src=Path('bin-src/native')
cmds=[]
if mode in ('build','verify'):
    for name in names:
        # Inline the shared header to keep guest include paths independent.
        data=(src/(name+'.c')).read_bytes().replace(b'#include "common.h"',(src/'common.h').read_bytes())
        disk.file(2,name+'.c',data,0o100644)
        cmds.append('cc -kr -O -mbrk -o '+name+' '+name+'.c')
else:
    cmds=['/bin/dirname /usr/local/bin/hello','/bin/basename /usr/local/bin/hello.c .c','/bin/echo hello world','/bin/echo ABCDEFGHIJKLMNOPQRSTUVWXYZ']*3
    cmds+=['/bin/dirname /','/bin/dirname abc','/bin/basename /abc/def','/bin/echo hello | /bin/cat',
           '/bin/basename /a/b/file.txt .zzz','/bin/dirname /a/b///',
           '/bin/basename','/bin/echo $?','/bin/echo -n hi | /bin/cat',
           '/bin/echo nice   day','/bin/echo $?','fsck']
script=Path('tests/test-apple2js.cjs').read_text()
# Record the scheduled command from entry to the BRK exit opcode.
hook = r"""
    let startCycle=0, bodyCycles=0;
    function step(){
        const pcBench=cpu.getPC();
        if(pcBench===0x8000 && !startCycle) startCycle=cpu.getCycles();
        if(startCycle && !bodyCycles && pcBench>=0x8000 && pcBench<0x9d00 &&
            cpu.read(pcBench)===0 && cpu.read(pcBench+1)===60)
            bodyCycles=cpu.getCycles()-startCycle;
"""
assert script.count("function step(){")==1
script=script.replace("function step(){",hook)
boot="else await until('','Cards: last scan');"
assert script.count(boot)==1
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(deps).resolve())
    (folder/'boot.cjs').write_text(script.replace(boot,boot+probe))
    (folder/'private.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=banks,TIMER='2' if mode=='irq' else '0',MB_SLOT='1' if mode=='irq' else '0',INIT_TEST='1',COMMANDS=json.dumps(cmds),IMAGE=str(folder/'private.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,env=env,check=True)
    after=Volume((folder/'post.po').read_bytes())
if mode in ('build','verify'):
    for name in names:
        assert name in after.entries(2)
        raw=after.bytes(after.entries(2)[name])
        print(name,len(raw),raw[:24].hex())
        if mode=='verify':
            assert raw==(src/name).read_bytes()
        else:
            (src/name).write_bytes(raw)
