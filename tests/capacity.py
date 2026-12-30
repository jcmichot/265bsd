"""Verify pipe descriptors, script buffering and process names."""
from pathlib import Path
import tempfile, sys, os, subprocess, hashlib
sys.path.insert(0,'tools')
from installbin import Volume
image=Volume(bytearray(Path(sys.argv[2]).read_bytes()))
# An entire compound command must be retained until fi.
script=b'if true; then\n'+(b'echo '+b'x'*95+b'\n')*8+b'echo WIDE-OK\nfi\n'
image.file(10,'wideprobe',script,0o100555)
from aout import image as executable
with tempfile.TemporaryDirectory() as build:
    binary=Path(build)/'pipeprobe'
    source_file=binary.with_suffix('.s')
    source_file.write_bytes(Path('tests/pipes4.s').read_bytes())
    subprocess.run(['cl65','-t','none','-C','kernel-src/app.cfg','-o',str(binary),str(source_file)],check=True)
    image.file(10,'pipeprobe',executable(binary.read_bytes(),0),0o100555)
    source_file.write_bytes(Path('kernel-src/sigwatch.s').read_bytes())
    subprocess.run(['cl65','-t','none','-C','kernel-src/app.cfg','-o',str(binary),str(source_file)],check=True)
    image.file(10,'longcommand',executable(binary.read_bytes(),0),0o100555)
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
            if(reads>3 && !keys.length && screen().endsWith(expected) && (input!=="start longcommand" || screen().includes("READY"))){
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
    await prompt('run /bin/pipeprobe','$ _');
    console.log(screen());
    assert.ok(screen().includes('FOUR-OK'));
    await prompt('sh /bin/wideprobe','$ _');
    console.log(screen());
    assert.ok(screen().includes('WIDE-OK'));
    await prompt('start longcommand','$ _');
    await prompt('ps','$ _');
    console.log(screen());
    assert.ok(screen().split('ps\n').pop().includes('longcommand'));
    await prompt('id','$ _');console.log(screen());assert.ok(screen().split('id\n').pop().includes('demo'));
    console.log('CAPACITY PASS');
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

