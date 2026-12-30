"""Slot 5 only. Execute the shipped command against a standalone register model."""
import os,subprocess,tempfile,sys,struct
from pathlib import Path
from scapy.config import conf
import scapy.interfaces
conf.ifaces.reload=lambda: None
conf.route_autoload=False
conf.route6_autoload=False
from scapy.layers.l2 import Ether,ARP
from scapy.layers.inet import IP,UDP
from scapy.packet import Raw
host,client='192.0.2.1','192.0.2.65'
peer='02:00:00:00:00:01'
mac='02:65:02:00:00:65'
regs=bytearray(16)
pp=bytearray(65536)
pp[0:2]=b'\x0e\x63'
pp[0x139]=1
tx=bytearray()
queue=[]
received=[]
index=0
def incoming(pkt):
    data=bytes(pkt)
    queue.append(struct.pack('>HH',256,len(data))+data)
def respond(raw):
    f=Ether(raw)
    assert f.src==mac
    if ARP in f:
        assert f[ARP].psrc==client
        if f[ARP].op==1:
            incoming(Ether(src=peer,dst=mac)/ARP(op=1,hwsrc=peer,psrc=host,pdst=client))
            incoming(Ether(src=peer,dst=mac)/ARP(op=2,hwsrc=peer,psrc=host,hwdst=mac,pdst=client))
        else:
            assert f[ARP].op==2 and f[ARP].pdst==host
            received.append('arp')
        return
    assert f.dst==peer and f[IP].src==client and f[IP].dst==host
    ip=IP(raw[14:14+f[IP].len])
    assert ip[UDP].dport==6502 and ip[UDP].sport==49165
    expected=bytes(ip)
    del ip.chksum,ip[UDP].chksum
    assert bytes(ip)==expected
    payload=bytes(ip[UDP].payload)
    received.append(payload)
    response=Ether(src=peer,dst=mac)/IP(src=host,dst=client)/UDP(sport=6502,dport=49165)/Raw(payload)
    for layer in [IP,UDP]:
        bad=response.copy()
        bad[layer].chksum=1
        incoming(bad)
    frag=response.copy()
    frag[IP].flags='MF'
    incoming(frag)
    incoming(response)
def port(i,write,v):
    global index
    ptr=regs[10]+256*regs[11]
    if write:
        regs[i]=v
        if i in (12,13): pp[ptr+i-12]=v
        if i<2:
            assert i==len(tx)%2
            tx.append(v)
            if len(tx)==regs[6]+256*regs[7]:
                assert pp[0x112]==192 and pp[0x105]==13
                respond(bytes(tx))
                tx.clear()
        return 0
    if i<2 and queue:
        assert i==((index&1)^(index<4))
        v=queue[0][index]
        index+=1
        if index==len(queue[0]):queue.pop(0);index=0
        return v
    if i in (12,13):
        if ptr==0x124:return int(bool(queue) and i==13)
        return pp[ptr+i-12]
    return regs[i]
probe="""
    else {
        await until('','Welcome to 2.65BSD');
        await until('uname -v','2.65BSD 0.27.39');
        for(const arg of ['',' bonjour7']){
            const t=cpu.getCycles();
            await until('csudp'+arg,'CSUDP OK');
            console.log('CSUDP cycles',cpu.getCycles()-t);
        }
        await until('sysctl kern.osrelease','kern.osrelease: 0.27.39');
        return null;
    }
"""
ports="""
const input=fs.openSync('request','w'),output=fs.openSync('response','r');
const msg=Buffer.alloc(3);
function slot5(o,v){
    msg[0]=o;msg[1]=v===undefined?0:1;msg[2]=v||0;
    fs.writeSync(input,msg);
    if(fs.readSync(output,msg,0,1)!==1)throw Error('port disconnected');
    return msg[0];
}
"""
src=Path('tests/test-apple2js.cjs').read_text()
src=src.replace('    const io={',ports+'\n    const io={')
src=src.replace('ioSwitch(o,v) {','ioSwitch(o,v) { if(o>=208&&o<=223)return slot5(o,v);')
src=src.replace("    else await until('','Cards: last scan');",probe)
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(src)
    (folder/'input.po').write_bytes(Path(sys.argv[2]).read_bytes())
    for name in ['request','response']:os.mkfifo(folder/name)
    env=dict(os.environ,BANKS=sys.argv[3],TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE=str(folder/'input.po'),REPEATS='1',LAB_SERVER=host)
    proc=subprocess.Popen(['node','boot.cjs','--console'],cwd=work,env=env)
    try:
        with (folder/'request').open('rb') as r,(folder/'response').open('wb',buffering=0) as w:
            while data:=r.read(3):
                offset,wr,v=data
                w.write(bytes([port(offset-208,wr,v)]))
        assert proc.wait()==0 and received==['arp',b'2.65BSD','arp',b'bonjour7'] and not queue,received
        print('PASS native ARP, IPv4, UDP echo, checksums and fragment rejection')
    finally:
        if proc.poll() is None:proc.kill()
