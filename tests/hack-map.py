"""Exercise the linked map codec with the Apple2js 65C02 core."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

deps, build = map(Path, sys.argv[1:])
symbols = (build/'aux.map').read_text()
def address(name):
    return int(re.search(r'\b'+name+r' +([0-9A-F]+) RLA', symbols)[1],16)

entries = [address(k) for k in ('_packmap','_unpackmap','_levl')]
prefix = Path('tests/test-apple2js.cjs').read_text().split('async function boot')[0]
probe = r"""
const cpu = new CPU6502({flavor:'rockwell65c02'});
const mem = new RAM(0,255);
cpu.addPageHandler(mem);
const image=fs.readFileSync('guest');
for(let i=0;i<65536;i++) mem.write(i>>>8,i&255,image[i]);
const state=cpu.getState();
const buf=0x40f9;
function store(p,v){mem.write(p>>>8,p&255,v);}
function load(p){return mem.read(p>>>8,p&255);}
function call(pc){
    store(510,255);store(511,0x7b);
    cpu.setState({...state,a:buf&255,x:buf>>>8,sp:253,pc,s:0x24});
    for(let i=0;i<200000 && cpu.getPC()!==0x7c00;i++)cpu.step();
    const result=cpu.getState();
    assert.equal(result.pc,0x7c00);
    return result.a+256*result.x;
}
for(const run of [1,3,4,7,254,255,256,1760]){
    const original=Array.from({length:3520},(_,i)=>
        (Math.floor(i/(2*run))*37+17*(i%2))&255);
    original.forEach((v,i)=>store(map+i,v));
    store(buf+1536,111);
    const length=call(pack);
    assert.equal(load(buf+1536),111);
    if(run<=3){assert.equal(length,0);continue;}
    assert.ok(length>0 && length<=1536);
    store(buf+length,0);
    for(let i=0;i<3520;i++)store(map+i,0);
    assert.equal(call(unpack),length);
    original.forEach((v,i)=>assert.equal(load(map+i),v));
    store(map+3520,99);
    store(buf+length-3,255);
    assert.equal(call(unpack),0);
    assert.equal(load(map+3520),99);
    store(buf,0);
    assert.equal(call(unpack),0);
}
console.log("Map round trips, raw fallback and malformed runs OK");
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(deps.resolve())
    (folder/'guest').write_bytes((build/'bin/hack').read_bytes()[-65536:])
    (folder/'test.cjs').write_text(prefix+f'const [pack,unpack,map]={entries};\n'+probe)
    subprocess.run(['node','test.cjs'],cwd=folder,check=True)
