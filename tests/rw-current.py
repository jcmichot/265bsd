"""Model two writable block devices, using the guest formatter and kernel."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
v=Volume(bytearray(Path(os.environ.get('BSD65_BOOT','265bsd-02716.po')).read_bytes()))
for name in ['home','work']:
    if name not in v.entries(2):v.directory(2,name)
s=Path('tests/test-apple2js.cjs').read_text()
s=s.replace('cpu.step();',r"""
    if(globalThis.media && media.has(cpu.read(0x43)) &&
       (cpu.getPC()===0x880||cpu.read(0x2ff)===0xb6)){
        const d=media.get(cpu.read(0x43)), op=cpu.read(0x42);
        const b=512*(cpu.read(0x46)+256*cpu.read(0x47));
        const a=cpu.read(0x44)+256*cpu.read(0x45);
        assert.ok(b+512<=d.length);
        if(op===1)for(let j=0;j<512;j++)cpu.write(a+j,d[b+j]);
        else if(op===2){
            // A controller may acknowledge writes without storing them.
            if(globalThis.dropWrite)globalThis.dropped++;
            else for(let j=0;j<512;j++)d[b+j]=cpu.read(a+j);
        }
        else assert.equal(op,7);
        if(cpu.getPC()===0x880){
            const old=[cpu.read(0x880),cpu.read(0x881)];
            cpu.write(0x880,0x18);cpu.write(0x881,0x60);
            cpu.step();cpu.step();
            cpu.write(0x880,old[0]);cpu.write(0x881,old[1]);
        }else{cpu.write(0x2fe,0);cpu.write(0x2ff,0);}
    }else cpu.step();
""")
probe=r"""
    globalThis.media=new Map();
    Buffer.from('BSD6').forEach((b,i)=>cpu.write(0x8a0+i,b));
    for(let i=0;i<2;i++){
        const blocks=process.env.LARGE_V7 ? (i?65535:32768) : 280;
        media.set(cpu.read(0x883)|(i||128),Buffer.alloc(512*blocks));
        cpu.write(0x2b6+2*i,blocks&255);cpu.write(0x2b7+2*i,blocks>>8);
        await until('newfs -F /dev/hd'+(2+i),'NEWFS OK');
    }
    await until('mount -t v7 -o rw /dev/hd2 /home','/home  rw');
    await until('mount -o rw -t v7 /dev/hd3 /work','/work  rw');
    await until('mkdir /home/test','');
    await until('cd /home/test','');
    await until('write a alpha','SAVED');
    await until('write /work/a beta','SAVED');
    await until('append a gamma','SAVED');
    await until('mkfile big 15','7680');
    await until('cd /','');
    await until('umount /home','unmounted');
    await until('mount -t v7 /dev/hd2 /home','/home  ro');
    await until('cat /home/test/a','alpha\ngamma');
    await until('write /home/test/a no','WRITE ERROR');
    await until('cat /work/a','\nbeta\n');
    await until('ls -l /home/test','7680');
    await until('cksum /home/test/big','1811709843 7680 /home/test/big');
    await until('umount /home','unmounted');
    await until('mount -t v7 -o rw /dev/hd2 /home','/home  rw');
    await until('rm /home/test/big','REMOVED');
    await until('ln /home/test/a /home/test/b','');
    await until('rm /home/test/a','REMOVED');
    await until('cat /home/test/b','alpha\ngamma');
    await until('rm /home/test/b','REMOVED');
    await until('rmdir /home/test','');
    await until('umount /home','unmounted');
    await until("write /etc/fstab '/dev/hd2 /home v7 rw 0 0'",'SAVED');
    await until('mount -a','/home');
    await until('write /home/start yes','SAVED');
    await until('cat /home/start','yes');
    await until('df -i','/home');
    console.log(screen());
    if(process.env.LARGE_V7)assert.ok(screen().includes('1016'));
    globalThis.dropped=0;
    globalThis.dropWrite=true;
    await until('append /home/start bad','DISK ERROR');
    globalThis.dropWrite=false;
    assert.equal(globalThis.dropped,1);
    await until('append /home/start bad','WRITE ERROR');
    await until('cat /home/start','yes');
    await until('write /work/b isolated','SAVED');
    await until('cat /work/b','isolated');
    await until('fsck','FSCK OK');
    console.log('RW PASS');return null;
"""
s=s.replace('if(process.env.PCC_TEST){','if(true){'+probe+'}if(process.env.PCC_TEST){')
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (root/'test.po').write_bytes(v.data)
    (root/'boot.cjs').write_text(s)
    subprocess.run(['node','boot.cjs','--console'],cwd=root,check=True,
        env=dict(os.environ,TIMER='2',MB_SLOT='1',BANKS='64',IMAGE=str(root/'test.po')))
