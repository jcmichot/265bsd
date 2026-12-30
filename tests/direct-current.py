"""Check actual 65C02 fetches and results, including the main-RAM fallback."""
from pathlib import Path
import tempfile,sys,os,subprocess
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
probe=r"""
    await until('mpcheck','MP1 fork execve wait OK');
    await until('mpcheck reject','MP1 invalid exec preserved');
    await until('b2e 2**8','\n256\n');
    if(nb>=8){
        await until('mbtest','multi-bank OK');
        await until('mbtest depth','depth rejected');
    }
    console.log("Direct fetches",directMP,directMB);
    if(nb===64)assert.ok(directMP>0 && directMB>0);
    await until('fsck','FSCK OK');
    return;
"""
# Count instruction reads on the AUX bus, not equality of copied bytes.
src=src.replace('let bank=0;', 'let bank=0,directMP=0,directMB=0,fetchPC=-1;')
src=src.replace('auxTraffic++;return banks[bank].read(p,o);',"""
    auxTraffic++;
    if(bank && ((p<<8)|o)===fetchPC){
        if(fetchPC===0x1000)directMB++;
        if(fetchPC===0x9000)directMP++;
    }
    return banks[bank].read(p,o);""")
src=src.replace('const pc=cpu.getPC();',"""
    const pc=cpu.getPC();
    fetchPC=(cmd.startsWith('mbtest') && pc===0x1000 ||
             cmd.startsWith('mpcheck') && pc===0x9000) ? pc : -1;
""")
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=240,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(Path('265bsd-02716.po').resolve()),INIT_TEST='1'))
