"""Run real 65C02 clients with simulated W5100 peers on Apple2JS."""
from pathlib import Path
import tempfile, subprocess, sys, os
deps,image=sys.argv[1:3]
mode=sys.argv[3] if len(sys.argv)>3 else 'NO'
sys.path.insert(0,'tools')
from installbin import Volume
from hashlib import sha256
source=Path('tests/test-apple2js.cjs').read_text()
source=source.replace('    const io={',Path('tests/net-w5100.cjs').read_text()+'\n    const io={')
source=source.replace('ioSwitch(o,v) {','ioSwitch(o,v) { if(o>=164&&o<=167)return w5100(o,v);')
probe=r"""
    await until('','Welcome to 2.65BSD');
    async function check(cmd,result){
        await until(cmd,'');
        const reply=screen().split('# '+cmd+'\n').at(-1);
        assert.ok(reply.includes(result),screen());
        console.log('PASS',cmd,result);
    }
    if(process.env.NET_MODE==='STATIC'){
        await check('dns 10.1.2.99','DNS 10.1.2.99');
        await check('dhcp -r','ue0 10.1.2.3');
        await check('ifconfig','10.1.2.3');
        await check('dns','DNS 10.1.2.53');
        assert.deepEqual([...chip.subarray(1,9)],[10,1,2,1,255,255,255,0]);
        return null;
    }
    if(process.env.NET_MODE==='DHCP'){
        await check('ifconfig','10.0.0.8');
        await check('cat /etc/resolv.conf','nameserver 10.0.0.53');
        return null;
    }
    assert.equal(mr,0,'Disabled setup must leave W5100 idle');
    await check('dns 10.0.0.2','DNS 10.0.0.2');
    await check('cat /etc/resolv.conf','nameserver 10.0.0.2');
    await check('dhcp','DHCP BOUND 10.0.0.8');
    await check('dns','DNS 10.0.0.53');
    await check('nslookup srv.test','A 10.0.0.7');
    await check('wget --user joe --password bad http://srv.test/a','SESSION ERROR');
    await check('wget --user joe --password abc http://srv.test/a','SESSION OK');
    await check('wc -c a','4804');
    await check('wget --user=joe --password=bad ftp://srv.test/b','SESSION ERROR');
    await check('wget -O b --user=joe --password=abc ftp://srv.test/file','SESSION OK');
    await check('wc -c b','4804');
    await check('ftp srv.test put b','SESSION OK');
    assert.equal(upload,payload.toString());
    upload='';
    await check('ftp srv.test get c','SESSION OK');
    await check('ftp 10.0.0.7 put a','SESSION OK');
    assert.equal(upload,payload.toString());
    await check('wget --user joe --password abc http://srv.test/short','SESSION ERROR');
    await check('wget -O short ftp://srv.test/c','SESSION OK');
    await check('wget ftp://srv.test/a','FILE EXISTS');
    await check('wget https://srv.test/file','ftp host');
    await check('wget --user=joe --password=abc -O port http://srv.test:8080/a','SESSION OK');
    await check('fsck','FSCK OK');
    return null;
"""
mark="    else await until('','Cards: last scan');"
assert mark in source
source=source.replace(mark,"    else {"+probe+"\n    }",1)
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    (tmp/'deps').symlink_to(Path(deps).resolve())
    (tmp/'boot.cjs').write_text(source)
    disk=Volume(bytearray(Path(image).read_bytes()))
    if mode!='NO':
        old=disk.bytes(disk.entries(11)['rc.conf'])
        config=b'ifconfig_ue0="DHCP"\n' if mode=='DHCP' else (
            b'ifconfig_ue0="inet 10.1.2.3 netmask 255.255.255.0"\n'
            b'defaultrouter="10.1.2.1"\nnameserver="10.1.2.53"\n')
        disk.file(11,'rc.conf',config,0o100644,sha256(old).hexdigest())
    (tmp/'input.po').write_bytes(disk.data)
    subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,
        env=dict(os.environ,NET_MODE=mode,BANKS='1',TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(tmp/'input.po')))
