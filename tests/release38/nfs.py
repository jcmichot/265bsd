"""Private W5100 to UNFS3 loopback test. Run from 265bsd as a normal user."""
import os,sys,subprocess,tempfile,time
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume
banks=int(os.environ.get('BANKS',1))
port=22000+banks
source=Path('tests/test-apple2js.cjs').read_text()
chip=Path('tests/net-w5100.cjs').read_text()
bridge=r"""
const udpSocket=require('node:dgram').createSocket('udp4');
let calls=0;
udpSocket.on('message',(data,info)=>{
    const p=info.port===Number(process.env.PORT)?2049:20048;
    supply(1024,Buffer.concat([Buffer.from([127,0,0,1,p>>8,p&255,data.length>>8,data.length&255]),data]));
});
function send(s,data){
    assert.equal(chip[s],2);
    assert.deepEqual([...chip.subarray(s+12,s+16)],[127,0,0,1]);
    const p=chip.readUInt16BE(s+16);
    assert.ok(p===2049||p===20048);
    if(data.readUInt32BE(20)===6) calls++;
    udpSocket.send(data,Number(process.env.PORT)+(p===2049?0:100),'127.0.0.1');
}
"""
chip=chip[:chip.index('function udp')]+bridge+chip[chip.index('function command'):]
source=source.replace('    const io={',chip+'\n    const io={').replace('ioSwitch(o,v) {','ioSwitch(o,v) { if(o>=164&&o<=167)return w5100(o,v);')
probe=r"""
    else {
        try {
            await until('','Welcome to 2.65BSD');
            await until('uname -v','0.27.38');
            await until('ifconfig 10.0.0.8 255.255.255.0 10.0.0.1','W5100');
            await until('nfs 127.0.0.1 20048 '+process.env.EXPORT,'NFS /net RO');
            await until('ls /net','f256');
            await until('cat /net/note','NFS read test');
            for(const k of [32,150,256]){
                calls=0;
                const start=cpu.getCycles();
                await until('nfs get /net/f'+k+' /f'+k,'NFS GET OK');
                const cycles=cpu.getCycles()-start;
                console.log('RESULT',nb,k,calls,cycles,(k*1024*1023000/cycles).toFixed(2));
                assert.equal(calls,k*2);
            }
            await until('nfs get /net/f32 /f256','NFS ERROR');
            await until('nfs umount','NFS OFF');
            await until('sync','');
            fs.writeFileSync('post.po',Buffer.from((await sp.getBinary(1)).data));
        } finally {udpSocket.close();}
        return null;
    }
"""
source=source.replace("    else await until('','Cards: last scan');",probe,1).replace('300000:80000','3000000:80000')
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    (tmp/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (tmp/'boot.cjs').write_text(source)
    pub=tmp/'pub'
    pub.mkdir()
    (pub/'note').write_text('NFS read test\n')
    for k in (32,150,256):
        (pub/f'f{k}').write_bytes(bytes(range(256))*4*k)
    conf=tmp/'exports'
    conf.write_text(f'{pub} 127.0.0.1(ro,insecure)\n')
    server=subprocess.Popen(['unfsd','-d','-p','-s','-l','127.0.0.1','-n',str(port),'-m',str(port+100),'-e',str(conf)],cwd=tmp)
    try:
        time.sleep(.25)
        assert server.poll() is None
        env=dict(os.environ,BANKS=str(banks),PORT=str(port),EXPORT=str(pub),TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(Path(sys.argv[2]).resolve()))
        subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,env=env,timeout=900)
        disk=Volume(bytearray((tmp/'post.po').read_bytes()))
        for f in pub.glob('f*'):
            assert disk.bytes(disk.entries(2)[f.name])==f.read_bytes()
            print('PASS',f.name)
    finally:
        server.terminate()
        server.wait()
