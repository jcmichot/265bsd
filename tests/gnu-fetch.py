"""Observe RAMWorks opcode reads during a real Readline editing session."""
from pathlib import Path
import tempfile,sys,os,subprocess
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
probe=r"""
    // Type the argument first. Ctrl-A inserts the missing command.
    keys.push(...Buffer.from('/bin/bash-2.05b --norc -i\rREADLINE65\x01echo \x05\rexit\r'));
    await until('', '\nREADLINE65\n');
    console.log(screen());
    console.log('Auxiliary opcode fetches by code bank',opcodes);
    assert.ok(opcodes.filter(n=>n>0).length>4);
    await until('fsck','FSCK OK');
    return;
"""
src=src.replace('let bank=0;', 'let bank=0,fetchPC=-1; const opcodes=Array(20).fill(0);')
src=src.replace('auxTraffic++;return banks[bank].read(p,o);',"""
    auxTraffic++;
    if(bank>=43 && bank<63 && ((p<<8)|o)===fetchPC){
        opcodes[bank-43]++;
        fetchPC=-1;
    }
    return banks[bank].read(p,o);""")
src=src.replace('const pc=cpu.getPC();',"""
    const pc=cpu.getPC();
    fetchPC=(pc>=0x800 && pc<0x9800 || pc>=0xa000 && pc<0xc000) ? pc : -1;
""")
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=420,
        env=dict(os.environ,BANKS='64',TIMER='2',MB_SLOT='1',
                 IMAGE=str(Path('265bsd-02739.po').resolve()),INIT_TEST='1'))
