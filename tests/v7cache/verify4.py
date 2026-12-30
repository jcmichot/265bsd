"""Corrupt only the final byte of a superblock readback."""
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
    const write=sp.writeBlock.bind(sp), read=sp.readBlock.bind(sp);
    let verify=false, flipped=false;
    sp.writeBlock=async(...args)=>{
        if(args[1]===1)verify=true;
        return write(...args);
    };
    sp.readBlock=async(...args)=>{
        const result=await read(...args);
        if(verify && args[1]===1){
            const page=args[2].hi+1;
            assert.equal(args[2].lo,0);
            main.write(page,255,main.read(page,255)^1);
            verify=false;
            flipped=true;
        }
        return result;
    };
    await until('echo test >/home/new','');
    assert.ok(flipped);
    await until('diskerr','BLOCK 1 STATUS $FE VERIFY FAILED LOCKED RO');
    console.log('PASS superblock byte 511');
    return;
"""
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    (tmp/'deps').symlink_to(Path(deps).resolve())
    (tmp/'boot.cjs').write_text(harness.replace(marker,probe+marker))
    subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,
        env=dict(os.environ,BANKS='1',TIMER='0',MB_SLOT='0',INIT_TEST='1',
                 IMAGE=str(Path(image).resolve())))
