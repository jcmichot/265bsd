"""Run Hack's linked byte multiplier through the Apple2js 65C02 core."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

deps, build = map(Path, sys.argv[1:])
symbols = (build/'aux.map').read_text()
entry = int(re.search(r'\bmul8x16 +([0-9A-F]+) RLA', symbols)[1],16)-2
sp = int(re.search(r'\bsp +([0-9A-F]+) RLZ', symbols)[1],16)
prefix = Path('tests/test-apple2js.cjs').read_text().split('async function boot')[0]
probe = r"""
const cpu = new CPU6502({flavor:'rockwell65c02'});
const mem = new RAM(0,255);
cpu.addPageHandler(mem);
const image=fs.readFileSync('guest');
for(let i=0;i<65536;i++) mem.write(i>>>8,i&255,image[i]);
assert.equal(image[entry],0x85); // STA ptr4 precedes mul8x16
let cases=0;
const state=cpu.getState();
for(let a=0;a<256;a++){
    for(let b of [...Array(256).keys(),256,257,511,1023,32767,32768,65534,65535]){
        mem.write(0,zp,0);mem.write(0,zp+1,0x7f);
        mem.write(0x7f,0,b&255);mem.write(0x7f,1,b>>>8);
        mem.write(1,254,0xff);mem.write(1,255,0x7b);
        cpu.setState({...state,a,x:0,sp:253,pc:entry,s:0x24});
        for(let i=0;i<250 && cpu.getPC()!==0x7c00;i++)cpu.step();
        const result=cpu.getState();
        assert.equal(result.pc,0x7c00);
        assert.equal(result.a+256*result.x,(a*b)&65535);
        assert.equal(mem.read(0,zp),2);
        cases++;
    }
}
console.log(cases,'products OK');
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(deps.resolve())
    (folder/'guest').write_bytes((build/'bin/hack').read_bytes()[-65536:])
    (folder/'test.cjs').write_text(prefix+f'const entry={entry}, zp={sp};\n'+probe)
    subprocess.run(['node','test.cjs'],cwd=folder,check=True)
