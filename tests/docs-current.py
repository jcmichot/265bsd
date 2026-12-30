"""Boot a private disk, check the installed docs and mount four secondary volumes."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
v=Volume(bytearray(Path(os.environ.get('BSD65_BOOT','265bsd-02716.po')).read_bytes()))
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
s=s.replace("if(quick==='prodos'||process.env.TMP_TEST){","if(true){")
s=s.replace("await sp.setBinary(2,'prodos'", "globalThis.fixture=data;await sp.setBinary(2,'prodos'")
probe=r"""
    assert.ok(screen().includes("Project: https://github.com/jcmichot/265bsd"));
    console.log("BOOT",screen());
    for(const cmd of ['produce | consume','uptime','ls -la /','ls -FCa /bin']){
        await until(cmd,'');console.log('SNAP',screen());
    }
    await until('ls -l /usr/local/265BSD','TECH.TXT');
    for(const name of ['APPLESOFT.TXT','README.TXT','EMULATORS.TXT','UPDATE.TXT'])assert.ok(screen().includes(name));
    console.log('DOCS',screen());
    globalThis.media=new Map();
    Buffer.from('BSD6').forEach((b,i)=>cpu.write(0x8a0+i,b));
    for(let i=0;i<3;i++){
        const blocks=[64,32768,16384][i];
        media.set(cpu.read(0x883)|(i||128),i?Buffer.alloc(512*blocks):fixture);
        cpu.write(0x2b6+2*i,blocks&255);cpu.write(0x2b7+2*i,blocks>>8);
        if(i)await until('newfs -F /dev/hd'+(2+i),'NEWFS OK');
    }
    // Slot 6, drive 2 maps to virtual unit 64 + 2*(6-1) + 1.
    cpu.write(0x2c8+11,254);media.set(75,Buffer.alloc(280*512));
    await until('newfs /dev/fds6d2','preview only');
    await until('newfs -F /dev/fds6d2','NEWFS OK');
    await until('mkdir /floppy','');
    await until('mkdir /opt','');
    await until('mkdir /prodos','');
    await until('mount -t v7 -o rw /dev/hd3 /home','/home  rw');
    await until('mount -t v7 -o rw /dev/hd4 /opt','/opt   rw');
    await until('mount -t prodos /dev/hd2 /prodos','/prodos');
    await until('mount -t v7 -o rw /dev/fds6d2 /floppy','/floppy');
    await until('df -hi','');
    const df=screen().split('# df -hi').at(-1);
    for(const path of ['/home','/opt','/prodos','/floppy'])assert.ok(df.includes(path));
    console.log('RESULT',screen());
    assert.ok(df.indexOf('AUX /ram')>df.indexOf('/floppy'));
    const checkDF=async(cmd,expected)=>{
        await until(cmd,'');
        const report=screen().split('# '+cmd+'\n').at(-1);
        console.log(cmd,report);
        assert.deepEqual(report.match(/^\/dev\/\S+|^AUX/gm)||[],expected);
    };
    await checkDF('df / /home',['/dev/hd1','/dev/hd3']);
    await checkDF('df -hi /prodos /floppy',['/dev/hd2','/dev/fds6d2']);
    await checkDF('df -i /etc/hostname /bin',['/dev/hd1']);
    await checkDF('df /tmp',['/dev/hd1','AUX']);
    await checkDF('df /missing /opt',['/dev/hd4']);
    await until('cd /home','');
    await checkDF('df .',['/dev/hd3']);
    return null;
"""
s=s.replace("await until('','Cards: last scan');","await until('','Welcome to 2.65BSD');if(true){"+probe+"}")
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (root/'test.po').write_bytes(v.data)
    (root/'boot.cjs').write_text(s)
    subprocess.run(['node','boot.cjs','--console'],cwd=root,check=True,
        env=dict(os.environ,TIMER='2',MB_SLOT='1',BANKS='64',IMAGE=str(root/'test.po')))
