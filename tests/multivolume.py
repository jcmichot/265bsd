"""Inject block media at the ProDOS driver entry, keeping guest FS code intact."""
import hashlib, json, os, subprocess, sys, tempfile
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume

v=Volume(bytearray(Path(os.getenv('V7_IMAGE','265bsd-02739.po')).read_bytes()))
checks=[]
for i in [0,3,55,56,64,513]:
    data=bytes((j*37+1)%256 for j in range(i))
    name='msg'+str(i)
    v.file(2,name,data,0o100644)
    for alg in ('sha1','sha256'):
        checks.append([alg+' -q '+name,hashlib.new(alg,data).hexdigest()])
    checks.append(['cksum '+name,subprocess.check_output(['cksum'],input=data).decode().strip()+' '+name])
# The upper six bits of a mounted inode handle encode its volume.
# Verify a real, addressable file as well as an out-of-range lookup.
motd = v.entries(v.entries(2)['etc'])['motd']
assert 0 < motd < 1024
motd_sum = subprocess.check_output(['cksum'],input=v.bytes(motd)).decode().strip()
high_inode = v.entries(2)['msg3'] >= 1024
for i in range(17):
    v.directory(2,'m'+str(i))
s=Path('tests/test-apple2js.cjs').read_text()
s=s.replace('const blocks=bytes.length/512;', 'const blocks=bytes.length/512;')
s=s.replace('await sp.setBinary(2,\'prodos\'', 'globalThis.fixture=data;await sp.setBinary(2,\'prodos\'')
s=s.replace('cpu.step();',r"""
    if(cpu.getPC()===0x880 && globalThis.media && media.has(cpu.read(0x43))){
        const d=media.get(cpu.read(0x43));
        const b=512*(cpu.read(0x46)+256*cpu.read(0x47));
        const a=cpu.read(0x44)+256*cpu.read(0x45);
        assert.equal(cpu.read(0x42),1);
        assert.ok(b+512<=d.length);
        for(let j=0;j<512;j++)cpu.write(a+j,d[b+j]);
        const old=[cpu.read(0x880),cpu.read(0x881)];
        cpu.write(0x880,0x18);cpu.write(0x881,0x60);
        cpu.step();cpu.step();
        cpu.write(0x880,old[0]);cpu.write(0x881,old[1]);
    }else cpu.step();
""")
probe=r"""
    globalThis.media=new Map();
    const dev=[];
    cpu.write(0x2c6,127);
    for(let i=0;i<17;i++){
        const d=Buffer.from(fixture);
        d.write('DISK'+String(i).padStart(4,'0'),7*512);
        if(i<8){
            cpu.write(0x2b6+2*i,64);cpu.write(0x2b7+2*i,0);
            media.set(cpu.read(0x883)|(i||128),d);
            dev.push('hd'+(2+i));
        }else{
            cpu.write(0x2c8+i-8,254);
            media.set(64+i-8,d);
            dev.push('fds'+(1+((i-8)>>1))+'d'+(1+i%2));
        }
    }
    const mount=i=>'mount -t prodos /dev/'+dev[i]+' /m'+i;
    for(let i=0;i<16;i++)await until(mount(i),'ProDOS /m'+i+' RO');
    await until(mount(16),'16 volumes maximum');
    await until('df -h','/m15');
    for(let i=15;i>=0;i--)await until('cat /m'+i+'/hello','DISK'+String(i).padStart(4,'0'));
    await until('umount /m7','unmounted');
    await until(mount(16),'ProDOS /m16 RO');
    await until('cat /m16/hello','DISK0016');
    await until('cat /m15/sub/inner','NESTED');
    await until('umount /dev/hd3','unmounted');
    media.set(cpu.read(0x883)|1,initial);
    cpu.write(0x2b8,255);cpu.write(0x2b9,255);
    await until('mount -t v7 /dev/hd3 /m1','/m1 ');
    await until('cksum /m1/etc/motd','MOTD_RESULT');
    await until('cksum /m1/msg3','MSG_RESULT');
    await until('cd /m1','');
    await until('umount /m1','device busy');
    await until('cd ..','');
    await until('pwd','\n/\n');
    await until('cat /m0/sub/inner','NESTED');
    await until('fsck','FSCK OK');
    console.log('MULTI PASS');return null;
"""
probe=probe.replace('MOTD_RESULT',motd_sum+' /m1/etc/motd')
probe=probe.replace('MSG_RESULT','/m1/msg3: read error' if high_inode else '2834450606 3 /m1/msg3')
probe='for(const [cmd,expected] of '+json.dumps(checks)+')await until(cmd,expected);'+probe
s=s.replace('if(process.env.TMP_TEST){','if(true){'+probe)
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (root/'test.po').write_bytes(v.data)
    (root/'boot.cjs').write_text(s)
    subprocess.run(['node','boot.cjs','--console'],cwd=root,check=True,
        env=dict(os.environ,TMP_TEST='custom',TIMER='2',MB_SLOT='1',BANKS='64',IMAGE=str(root/'test.po')))
