"""Boot the modified copy on a 64+64 KiB Apple IIe and exercise live rsyncd."""
import os, sys, tempfile, subprocess, time
from pathlib import Path
d = Path('tests/release38').resolve()
source = Path('tests/test-apple2js.cjs').read_text()
chip = Path('tests/net-w5100.cjs').read_text()
chip = chip[:chip.index('function udp')] + (d/'bridge.cjs').read_text() + chip[chip.index('function command'):]
chip=chip.replace('18730','18880').replace('beginRx=','var beginRx=').replace('if(data.length===4', 'var endRx; if(data.length===4')
chip = chip.replace('if(v===16){','if(v===16){if(peer){peer.end();peer=null;}')
chip = chip[:chip.index('    if(v===4){')] + '    if(v===4)connectDaemon(s);\n' + chip[chip.index('    if(v===32){'):]
source = source.replace('    const io={',chip+'\n    const io={')
source = source.replace('ioSwitch(o,v) {','ioSwitch(o,v) { if(o>=164&&o<=167)return w5100(o,v);')
probe = """
    await until('','Welcome to 2.65BSD');
    console.log(screen().split('\\n').filter(l=>l.includes('Auxiliary RAM')||l.includes('W5100')).join('\\n'));
    await until('ifconfig 10.0.0.8 255.255.255.0 10.0.0.1','');
    async function syncTree(step,expected){
        const cmd='rsync -v -rtp 127.0.0.1:18880:pub/ /mirror';
        const start=requests;
        await until(cmd,'');
        console.log(screen());
        assert.ok(screen().includes(expected),screen());
        assert.equal(requests-start,parseInt(expected));
        await until('sync','');
        fs.writeFileSync(step+'.po',Buffer.from((await sp.getBinary(1)).data));
    }
    await syncTree(1,'3 transferred, 0 skipped');
    await syncTree(2,'0 transferred, 3 skipped');
    corrupt=true;
    await until('rsync --whole-file 127.0.0.1:18880:pub/sub/data /mirror/test.txt','V7 checksum failed');
    console.log('PASS rejected damaged payload');
    corrupt=false;
    fs.writeFileSync('pub/sub/data','WORLD!');
    fs.utimesSync('pub/sub/data',1700000050,1700000050);
    fs.chmodSync('pub/test.txt',0o640);
    await syncTree(3,'1 transferred, 2 skipped');
    return null;
"""
mark="    else await until('','Cards: last scan');"
assert mark in source
source=source.replace(mark,"    else {"+probe+"\n    }",1)
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    (tmp/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (tmp/'boot.cjs').write_text(source)
    pub=tmp/'pub'
    (pub/'sub').mkdir(parents=True)
    (pub/'test.txt').write_bytes(b'hello\n')
    (pub/'sub/empty').touch()
    (pub/'sub/data').write_bytes(b'hello!')
    (pub/'test.txt').write_bytes(bytes(range(256))*65+b'x')
    for f in [pub,*pub.rglob('*')]:
        f.chmod(0o751 if f.is_dir() else 0o654)
        os.utime(f,(1700000000,1700000000))
    conf=tmp/'rsyncd.conf'
    conf.write_text(f'address = 127.0.0.1\nport = 18880\nuse chroot = no\nread only = yes\n[pub]\npath = {pub}\n')
    print(subprocess.check_output(['rsync','--version'],text=True).splitlines()[0],flush=True)
    daemon=subprocess.Popen(['rsync','--daemon','--no-detach','--config='+str(conf)])
    try:
        time.sleep(.25)
        assert daemon.poll() is None
        env=dict(os.environ,BANKS=os.environ.get('BANKS','1'),TIMER='0',MB_SLOT='0',INIT_TEST='1',
                 IMAGE=str(Path(sys.argv[2]).resolve()))
        subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,env=env,timeout=450)
        sys.path.insert(0,'tools')
        from installbin import Volume
        import hashlib
        for step in (1,2,3):
            disk=Volume(bytearray((tmp/f'{step}.po').read_bytes()))
            assert '.rs65-list' not in disk.entries(2)
            for path in [pub,*pub.rglob('*')]:
                ino=disk.entries(2)['mirror']
                for part in path.relative_to(pub).parts:
                    ino=disk.entries(ino)[part]
                node=disk.node(ino)
                stamp=disk.word(node+56)*65536+disk.word(node+58)
                perm=disk.word(node)&511
                print(step,path.name,oct(perm),stamp)
                assert stamp==(1700000050 if step==3 and path.name=='data' else 1700000000)
                assert perm==(0o751 if path.is_dir() else 0o640 if step==3 and path.name=='test.txt' else 0o654)
                if path.is_file():
                    expected=b'hello!' if step<3 and path.name=='data' else path.read_bytes()
                    assert disk.bytes(ino)==expected
        print('PASS contents, modes, mtimes and payload requests')
    finally:
        daemon.terminate()
        daemon.wait()
