"""Simulate a controller silently discarding an indirect data write."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume
image=bytearray(Path('v11/V7-02739-WIP11.po').read_bytes())
Volume(image).file(2,'sentinel',b''.join(bytes([i+1])*512 for i in range(16)),0o100644)
code=Path('tests/test-apple2js.cjs').read_text()
mark="    else await until('','Cards: last scan');"
assert mark in code
code=code.replace(mark,"""
    else {
        await until('','Welcome to 2.65BSD');
        let drop=0;
        const write=sp.writeBlock.bind(sp);
        sp.writeBlock=async(d,b,address)=>{
            if(d===1 && address.hiByte()===0xac && address.loByte()===0 && address.readByte()===11 &&
               address.inc(511).readByte()===11 && !drop){
                console.log('DROP',b,address.hiByte());
                drop++;
                return 0;
            }
            return write(d,b,address);
        };
        await until('cp /sentinel /out','FILE ERROR');
        await until('diskerr','LOCKED RO');
        assert.equal(drop,1);
        assert.ok(screen().includes('$FE'));
        console.log('PASS indirect data verification');
        return null;
    }
""",1)
# Block one must be verified before spending even the first reservation.
if '--super' in sys.argv:
    start=code.index('if(d===1 && address.hiByte()')
    end=code.index('&& !drop',start)
    code=code[:start]+"if(d===1 && b===1 && cpu.read(0x68b6)>0 "+code[end:]
    code=code.replace("PASS indirect data verification","PASS reservation verification")
with tempfile.TemporaryDirectory() as t:
    wd=Path(t)
    (wd/'test.cjs').write_text(code)
    (wd/'test.po').write_bytes(image)
    (wd/'deps').symlink_to(Path(os.environ['DEPS']).resolve())
    env=dict(os.environ,BANKS='1',IMAGE='test.po',TIMER='0',MB_SLOT='0',INIT_TEST='1')
    subprocess.run(['node','test.cjs','--console'],cwd=wd,env=env,check=True)
