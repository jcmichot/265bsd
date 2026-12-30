"""Measure an unmodified boot disk using emulated CPU cycles."""
import os,sys,subprocess,tempfile
from pathlib import Path
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
probe=r"""
    if(process.env.TEST_BUSY){
        // Simulate a live tmpfs block at index 920 (directory group 3).
        // A failed claim must leave both its key and data untouched.
        const directory=banks[8], data=banks[36];
        assert.equal(directory.read(21,48),0);
        directory.write(21,48,42);
        data.write(32,0,123);
        await until('/bin/bash-2.05b --version','28 free high banks');
        assert.equal(directory.read(21,48),42);
        assert.equal(data.read(32,0),123);
        directory.write(21,48,0);
        await until('/bin/bash-2.05b --version','GNU bash, version 2.05b');
        console.log('Busy range protected and reusable');
        return;
    }

    const cmd='/bin/bash-2.05b --version';
    await until(cmd,'GNU bash, version 2.05b');
    const changed=[];
    for (let k=43;k<63;k++) for(let slot=0;slot<22;slot++){
        const b=banks[k], p=8*(1+slot+(slot>=18));
        if(b.read(p+7,251)!==0x88 && b.read(p+7,251)!==0x89)continue;
        // Alternate between a changed opcode and a stale build tag.
        const [page,offset]=changed.length%2?[p+7,240]:[p,0];
        const old=b.read(page,offset);
        b.write(page,offset,old^1);
        changed.push([b,page,offset,old]);
    }
    assert.ok(changed.length>1);
    await until(cmd,'GNU bash, version 2.05b');
    for (const [b,page,offset,old] of changed)
        assert.equal(b.read(page,offset),old);
    console.log("DAMAGED PAGES RELOADED",changed.length);
    await until('fsck','FSCK OK');
    return;
"""
assert mark in src
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,
        env=dict(os.environ,BANKS='64',TIMER='2',MB_SLOT='1',
                 IMAGE=str(Path(sys.argv[2]).resolve()),INIT_TEST='1'))
