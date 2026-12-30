"""Run from the 265bsd directory. No requests leave loopback by default."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

deps,image=sys.argv[1:]
harness=Path('tests/test-apple2js.cjs').read_text()
harness=harness.replace('    const io={',Path('netlab/ports.cjs').read_text()+'\n    const io={')
harness=harness.replace('ioSwitch(o,v) {','ioSwitch(o,v) { if(o>=164&&o<=167)return w5100(o,v);')
mark="    else await until('','Cards: last scan');"
assert mark in harness
probe=r"""
    else {
        await until('','Welcome to 2.65BSD');
        async function run(cmd,expected){
            const start=cpu.getCycles();
            await until(cmd,'');
            const cycles=cpu.getCycles()-start;
            const reply=screen().split('# '+cmd+'\n').at(-1);
            assert.ok(reply.includes(expected),screen());
            console.log('RESULT',cmd,cycles);
        }
        await run('dhcp','DHCP BOUND');
        await run('nslookup srv.test','A '+(process.env.LAB_SERVER||'127.0.0.1'));
        for(let i=0;i<Number(process.env.REPEATS||3);i++){
            await run('ftp srv.test get sample','SESSION OK');
            await run('ftp srv.test put sample','SESSION OK');
            await run('wget -O web http://srv.test/sample','SESSION OK');
            await run('ftp srv.test put web','SESSION OK');
            await run('rm sample','');
            await run('rm web','');
        }
        return null;
    }
"""
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    for name in ('request','response'):
        os.mkfifo(tmp/name,0o600)
    (tmp/'deps').symlink_to(Path(deps).resolve())
    (tmp/'boot.cjs').write_text(harness.replace(mark,probe))
    (tmp/'input.po').write_bytes(Path(image).read_bytes())
    server=subprocess.Popen([sys.executable,'netlab/servers.py',str(tmp/'files')],stdout=subprocess.PIPE)
    bridge=subprocess.Popen([sys.executable,'netlab/bridge.py',work])
    try:
        assert server.stdout.readline().strip()==b'READY'
        subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,timeout=600,
            env=dict(os.environ,BANKS='1',TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(tmp/'input.po')))
        server.terminate()
        server.wait()
        checks=server.stdout.read().decode().splitlines()
        assert checks==['VERIFIED sample','VERIFIED web']*int(os.environ.get('REPEATS','3')),checks
        print('verified uploads',len(checks))
        for name in ('sample','web'):
            data=(tmp/'files'/name).read_bytes()
            assert data==bytes(range(256))*32
            print(name,len(data),hashlib.sha256(data).hexdigest())
    finally:
        for proc in (server,bridge):
            proc.terminate()
            proc.wait()
