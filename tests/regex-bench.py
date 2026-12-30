"""Measure full commands, including cold start. Use a private image per run."""
from pathlib import Path
import tempfile,subprocess,sys,os
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace("if(quick==='bench'){","if(true){",1)
# Count the resident bridge's read trampoline, separately from SmartPort
# misses. The loader patches the JMP target after entering the command.
src=src.replace('let auxTraffic=0','let rxReads=0; let auxTraffic=0')
src=src.replace('cpu.step();','''if(cpu.getPC()===RX_READ_PC &&
                cpu.read(0x8000)===0x80 && cpu.read(RX_READ_PC)===0x4c)
                rxReads++;
                cpu.step();''')
probe=r"""
    for (const n of [1,16,32]) {
        for(const [cmd,expected] of [
            ["awk '/^(red|blue) [0-9]+$/ {k++} END {print k}' r"+n,"\n"+n+"\n"],
            ["ed r"+n+"\r/^blue/\rq","\nblue 22\n"],
            ["vi r"+n+"\r/^blue/\r:q!","VI EXIT"]]){
            rxReads=0; diskReads=0; diskWrites=0;
            const start=cpu.getCycles();
            await until(cmd,expected);
            console.log("MEASURE",nb,cmd.split(" ")[0],n,cpu.getCycles()-start,diskReads,diskWrites,rxReads);
            if(nb>=(cmd.startsWith('awk ')?4:5)&&!process.env.NO_RX_CACHE)assert.equal(rxReads,1);
            else assert.ok(rxReads>=2*n);
        }
    }
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v=Volume(bytearray(Path(os.environ.get('IMAGE','265bsd-02716.po')).read_bytes()))
    pcs=set()
    for name in ['awk','vi','ed']:
        prefix=v.bytes(v.entries(v.entries(2)['bin'])[name])[16:528]
        pcs.add(0x8000+prefix.index(bytes.fromhex('4c ff ff 4c ff ff'))+3)
    assert len(pcs)==1
    src=src.replace('RX_READ_PC',str(pcs.pop()))
    # Change only the bank threshold on the private control image.
    if os.environ.get('NO_RX_CACHE'):
        for name in ['awk','vi','ed']:
            ino=v.entries(v.entries(2)['bin'])[name]
            start=next(iter(v.blocks(ino)))*512
            signature=bytes([0xc9,4 if name=='awk' else 5,0x90])
            assert v.data[start:start+128].count(signature)==1
            v.data[v.data.index(signature,start,start+128)+1]=255
    for n in [1,16,32]:
        v.file(2,'r'+str(n),b'red 11\n'*(n-1)+b'blue 22\n',0o100644)
    (folder/'test.po').write_bytes(v.data)
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=420,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(folder/'test.po'),INIT_TEST='1'))
