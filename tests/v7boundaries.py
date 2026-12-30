"""Exercise V7 mapping changes and mutation with IRQs on a disposable disk."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0,'tools')
from rebuild_v7lib import Volume, read_file

deps,banks,image=sys.argv[1:]
volume=Volume(bytearray(Path(image).read_bytes()))
# Unique sector contents on both sides of the single and double indirect
# boundaries. Retain the final partial sector to check EOF handling.
pattern=bytes((i*37+(i>>8)*19+(i>>16))&255 for i in range(140*512+37))
volume.file(2,'pattern',pattern,0o100644)
volume.file(2,'patch',bytes(range(127)),0o100644)
probe=r"""
    for(const cmd of [
        'dd if=/pattern of=/first bs=512 skip=9 count=3',
        'dd if=/pattern of=/last bs=512 skip=137 count=4',
        'dd if=/pattern of=/part bs=513 count=3',
        'dd if=/patch of=/part bs=127 seek=4 conv=notrunc',
        'dd if=/pattern of=/full bs=512 count=3',
        'dd if=/pattern of=/full bs=512 skip=10 seek=1 count=1',
        'dd if=/full of=/again bs=2048',
        'dd if=/pattern of=/short bs=511 count=2',
        'rm /short',
        'dd if=/patch of=/short bs=127'
    ]){
        await until(cmd,'');
        console.log(cmd,screen().split('# '+cmd+'\n').at(-1).trim());
    }
    await until('fsck','FSCK OK');
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
script=Path('tests/test-apple2js.cjs').read_text()
boot="else await until('','Cards: last scan');"
assert script.count(boot)==1
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(deps).resolve())
    (folder/'boot.cjs').write_text(script.replace(boot,boot+probe))
    (folder/'private.po').write_bytes(volume.data)
    env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE=str(folder/'private.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,env=env,check=True,timeout=600)
    after=Volume((folder/'post.po').read_bytes())
full=pattern[:512]+pattern[5120:5632]+pattern[1024:1536]
for name,want in {
    'first':pattern[9*512:12*512], 'last':pattern[137*512:],
    'part':pattern[:508]+bytes(range(127))+pattern[635:1539],
    'full':full, 'again':full, 'short':bytes(range(127)), 'pattern':pattern
}.items():
    result=read_file(after,name)
    assert result==want,(name,len(result),len(want))
    print('PASS',name,len(result))
