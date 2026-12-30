"""Verify the shipped rsync client against a read-only loopback rsyncd."""
import hashlib
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
BASE = HERE.parents[2]
sys.path.insert(0,str(BASE/'tools'))
from installbin import Volume


def harness():
    cpu = (BASE/'tests/test-apple2js.cjs').read_text()
    chip = (BASE/'tests/net-w5100.cjs').read_text()
    bridge = (HERE/'rsync.cjs').read_text()
    chip = chip[:chip.index('function udp')]+bridge+chip[chip.index('function command'):]
    chip = chip.replace('if(v===16){','if(v===16){if(peer){peer.end();peer=null;}')
    chip = chip[:chip.index('    if(v===4){')]+'    if(v===4)connectDaemon(s);\n'+chip[chip.index('    if(v===32){'):]
    cpu = cpu.replace('    const io={',chip+'\n    const io={')
    cpu = cpu.replace('ioSwitch(o,v) {','ioSwitch(o,v) { if(o>=164&&o<=167)return w5100(o,v);')
    mark = "    else await until('','Cards: last scan');"
    assert mark in cpu
    return cpu.replace(mark,(HERE/'rsync-probe.cjs').read_text(),1)


def verify(tmp, pub):
    for step in (1,2,'damaged','same',3):
        disk=Volume(bytearray((tmp/f'{step}.po').read_bytes()))
        root=disk.entries(2)
        assert not any(name.startswith('.rs65-') for name in root)
        assert disk.bytes(root['single'])==(pub/'test.txt').read_bytes()
        for path in [pub,*pub.rglob('*')]:
            ino=root['mirror']
            for part in path.relative_to(pub).parts:
                ino=disk.entries(ino)[part]
            stamp=disk.word(disk.node(ino)+56)*65536+disk.word(disk.node(ino)+58)
            mode=disk.word(disk.node(ino))&511
            assert mode==(0o751 if path.is_dir() else 0o640 if step==3 and path.name=='test.txt' else 0o654)
            # Failed staging writes may legitimately touch the parent directory time.
            if not (step=='damaged' and path==pub):
                assert stamp==(1700000050 if step==3 and path.name=='data' else 1700000000)
            if path.is_file():
                expected=b'hello!' if step!=3 and path.name=='data' else path.read_bytes()
                assert disk.bytes(ino)==expected, (step,path.name)
                print(step,path.relative_to(pub),len(expected),oct(mode),stamp,hashlib.sha256(expected).hexdigest())
            else:
                assert not any(name.startswith('.rs65-') for name in disk.entries(ino))
        print('PASS snapshot',step,'single + three mirror files byte-identical to expectations')


def main(tmp):
    deps=Path(os.environ.get('DEPS',BASE.parent/'deps')).resolve()
    image=Path(sys.argv[1]).resolve()
    (tmp/'deps').symlink_to(deps)
    (tmp/'boot.cjs').write_text(harness())
    pub=tmp/'pub'
    (pub/'sub').mkdir(parents=True)
    (pub/'test.txt').write_bytes(bytes(range(256))*65+b'x')
    (pub/'sub/empty').touch()
    (pub/'sub/data').write_bytes(b'hello!')
    for path in [pub,*pub.rglob('*')]:
        path.chmod(0o751 if path.is_dir() else 0o654)
        os.utime(path,(1700000000,1700000000))
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0))
        port=sock.getsockname()[1]
    conf=tmp/'rsyncd.conf'
    conf.write_text(f'address = 127.0.0.1\nport = {port}\nuse chroot = no\nread only = yes\n[pub]\npath = {pub}\n')
    print('Disk SHA256', hashlib.sha256(image.read_bytes()).hexdigest(),flush=True)
    print(subprocess.check_output(['rsync','--version'],text=True).splitlines()[0],flush=True)
    daemon=subprocess.Popen(['rsync','--daemon','--no-detach','--config='+str(conf)],cwd=tmp)
    try:
        time.sleep(.25)
        assert daemon.poll() is None
        env=dict(os.environ,BANKS=os.environ.get('BANKS','1'),TIMER='0',MB_SLOT='0',INIT_TEST='1',
                 IMAGE=str(image),RSYNC_PORT=str(port),RELEASE=os.environ.get('RELEASE','0.27.39'))
        subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,env=env,timeout=900)
        verify(tmp,pub)
    finally:
        daemon.terminate()
        daemon.wait()


if __name__=='__main__':
    with tempfile.TemporaryDirectory() as work:
        main(Path(work))
