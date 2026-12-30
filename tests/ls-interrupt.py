"""Interrupt a running long listing and verify shell recovery."""
from pathlib import Path
import tempfile,sys,os,subprocess

source=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
probe=r"""
    keys.push(...Buffer.from("ls -la /bin\r"));
    const end=cpu.getCycles()+200000000;
    while(!screen().includes(" append")){
        if(cpu.getCycles()>end) throw Error(screen());
        for(let i=0;i<2000;i++)step();
        await tick();
    }
    const start=cpu.getCycles();
    keys.push(3);
    await until('','');
    console.log("Ctrl-C to prompt",cpu.getCycles()-start,screen().split('\n').slice(-5));
    assert.ok(!screen().includes(" wc"),screen());
    assert.ok(cpu.getCycles()-start<2000000);
    await until("echo RETURNED","RETURNED");
    await until("ls /bin/ls","/bin/ls");
    // Send a second interrupt while the directory is still being scanned.
    keys.push(...Buffer.from("ls -la /bin\r"));
    const early=cpu.getCycles()+3000000;
    while(cpu.getCycles()<early){
        for(let i=0;i<2000;i++)step();
        await tick();
    }
    const headers=screen().split('total ').length;
    keys.push(3);
    await until('','');
    assert.equal(screen().split('total ').length,headers);
    assert.ok(cpu.getCycles()-early<2000000,screen());
    console.log("Early Ctrl-C to prompt",cpu.getCycles()-early);
    await until("fsck","FSCK OK");
    return;
"""
assert mark in source
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(source.replace(mark,mark+probe,1))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=240,
        env=dict(os.environ,BANKS=os.getenv('BANKS','64'),TIMER='2',MB_SLOT='1',
                 IMAGE=str(Path(os.getenv('IMAGE','265bsd-02716.po')).resolve()),INIT_TEST='1'))
