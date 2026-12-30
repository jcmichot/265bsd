"""Drive the 65C02 console and check that input stays outside Readline."""
from pathlib import Path
import tempfile, sys, os, subprocess, hashlib
sys.path.insert(0,'tools')
from installbin import Volume
image=Volume(bytearray(Path(sys.argv[2]).read_bytes()))
ino=image.entries(11)['passwd']
old=image.bytes(ino).splitlines(keepends=True)[0]
# User 100 belongs to group 100. Only the second open should succeed.
for name,owner,mode in [('idA',100,0o100044),('idB',513,0o100040)]:
    image.file(14,name,b'X'*513,mode)
    ptr=image.node(image.entries(14)[name])
    image.put(ptr+4,owner)
    image.put(ptr+6,100)
from aout import image as executable
with tempfile.TemporaryDirectory() as work:
    src=Path(work)/'probe.s'
    src.write_bytes(Path('tests/uid-stat.s').read_bytes())
    binary=src.with_suffix('.bin')
    subprocess.run(['cl65','-t','none','-C','kernel-src/app.cfg','-o',str(binary),str(src)],check=True)
    image.file(10,'statprobe',executable(binary.read_bytes(),0),0o100555)
source=Path('tests/test-apple2js.cjs').read_text()
mark="    if(quick==='readonly'||quick==='discard'||process.env.PHASOR_MODE)await until"
probe=r"""
    async function prompt(input,expected) {
        reads=0;
        if(input!==null) keys.push(...Buffer.from(input+'\r'));
        const start=cpu.getCycles();
        for(let i=0;i<80000;i++){
            for(let j=0;j<2000;j++){
                if([0xc000+256*drive,0x801,0x1000].includes(cpu.getPC())) active=true;
                step();
            }
            if(reads>3 && !keys.length && screen().endsWith(expected)){
                console.log(expected,cpu.getCycles()-start);
                return;
            }
            if(i===5000)console.log(screen());
            await tick();
        }
        throw Error('timeout '+expected+'\n'+screen());
    }
    await prompt(null,'login:');
    await prompt('demo','Password:');
    await prompt('demo','$ _');
    await prompt('run /bin/statprobe','$ _');
    console.log(screen());
    assert.ok(screen().includes('STAT-OK'));
    return;
"""
assert mark in source
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    (tmp/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (tmp/'input.po').write_bytes(image.data)
    (tmp/'boot.cjs').write_text(source.replace(mark,probe+mark))
    subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,
        env=dict(os.environ,BANKS=sys.argv[3],TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(tmp/'input.po'),NO_AUTOLOGIN='1'))

