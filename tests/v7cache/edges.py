"""Cross an inode-sector boundary and simulate a discarded V7 write."""
from pathlib import Path
import tempfile, os, sys, subprocess
sys.path.insert(0,'tools')
from installbin import Volume
deps, image = sys.argv[1:]
harness = Path('tests/test-apple2js.cjs').read_text()
marker = "    if(quick==='readonly'||quick==='discard'||process.env.PHASOR_MODE)await until"
assert marker in harness
probe = r"""
    await until('','Welcome to 2.65BSD');
    const cmd=async command=>{await until(command,'');};
    await until('cd /home','');
    for(let i=0;i<10;i++)await cmd('echo data >rec'+i);
    await cmd('mkfifo fifo1');
    await cmd('mkdir child1');
    await cmd('rm rec5');
    await cmd('echo replaced >reused');
    await until('cat reused','replaced');
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    // The following free inode lies in block 1024. Silently discard
    // this write so that the normal verification path must catch it.
    const realWrite=sp.writeBlock.bind(sp);
    let dropped=false;
    sp.writeBlock=async(...args)=>{
        if(args[1]===1024){
            dropped=true;
            assert.equal(args[2].hi,0x69);
            assert.equal(args[2].lo,0);
            console.log('Dropped sector 1024 from V7 cache at $6900');
            return 0;
        }
        return realWrite(...args);
    };
    await cmd('echo lost >lost');
    assert.ok(dropped);
    await until('diskerr','VERIFY FAILED LOCKED RO');
    fs.writeFileSync('fault.po', Buffer.from((await sp.getBinary(1)).data));
    return;
"""
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    (tmp/'deps').symlink_to(Path(deps).resolve())
    (tmp/'boot.cjs').write_text(harness.replace(marker,probe+marker))
    subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,
        env=dict(os.environ,BANKS='1',TIMER='0',MB_SLOT='0',INIT_TEST='1',
                 IMAGE=str(Path(image).resolve())))
    for name in ['post.po','fault.po']:
        path=tmp/name
        v=Volume(path.read_bytes())
        entries=v.entries(14)
        for i in range(10):
            assert entries['rec'+str(i) if i!=5 else 'reused']==8192-i
        assert 'lost' not in entries and 'rec5' not in entries
        assert v.word(v.node(entries['fifo1']))==0o010644
        assert v.word(v.node(entries['child1']))==0o040755
        subprocess.run(['python3','tools/fsck.py',str(path)],check=True)
    print('BOUNDARY, REUSE, FIFO, DIRECTORY, V7 VERIFY PASS')
