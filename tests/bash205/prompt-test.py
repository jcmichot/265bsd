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

    keys.push(...Buffer.from('/bin/bash-2.05b -i\rPS1="P> "\recho FILE >/tmp/a\recho BACK\r/bin/cat /tmp/a\rPS1=\'\\w> \'\rcd /tmp\recho PASS\rexit\recho END\r'));
    await until('','END');
    const display=screen();
    console.log(display);
    for(const expected of ['P> echo BACK\nBACK','\nFILE\n','/tmp> echo PASS\nPASS','exit\n# echo END'])
        assert.ok(display.includes(expected),expected);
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
