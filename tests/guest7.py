"""Run unmodified Apple II clients. Forward each slot 2 bus cycle to Lua.
The peer below answers frames written to the slot 5 register double."""
from csbus import *
import os,subprocess,tempfile,sys
from pathlib import Path

sample=bytes(range(256))*12
state={}
uploaded=[]
def answer(port,data=b'',flags='PA'):
    s=state[port]
    inject(TCP(sport=port,dport=s['dst'],seq=s['seq'],ack=s['ack'],flags=flags)/data)
    s['seq']+=len(data)+int('S' in flags or 'F' in flags)

def step():
    while lua.eval(b'#frames'):
        f=frame()
        if ARP in f:
            bus.inbound(bytes(Ether(src=peer,dst=mac)/ARP(op=2,hwsrc=peer,psrc=host,hwdst=mac,pdst=client)))
            continue
        if UDP in f:
            u=f[UDP]
            data=bytes(u.payload)
            if u.dport==67:
                result=bytearray(data[:240])
                result[0]=2
                result[16:20]=addr(client)
                result.extend([53,1,2 if data[242]==1 else 5,54,4,*addr(host),1,4,255,255,255,0,3,4,*addr(host),6,4,*addr(host),255])
                result=bytes(result)
            else:
                assert u.dport==53 and data[12:22]==b'\x03srv\x04test\0'
                result=data[:2]+bytes.fromhex('81800001000100000000')+data[12:]
                result+=bytes.fromhex('c00c000100010000003c0004')+addr(host)
            inject(UDP(sport=u.dport,dport=u.sport)/result)
            continue
        t=f[TCP]
        p=t.dport
        # Ignore Ethernet padding.
        n=f[IP].len-20-4*t.dataofs
        payload=bytes(t.payload)[:n]
        if t.flags.S:
            state[p]=dict(seq=1234,dst=t.sport,ack=t.seq+1,buf=b'',pending=b'')
            answer(p,b'','SA')
            if p==21:answer(p,b'220 Ready\r\n')
            continue
        s=state[p]
        if t.flags.F:
            if p==42000 and s['buf']:
                assert s['buf']==sample
                uploaded.append(len(sample))
                answer(21,b'226 Uploaded\r\n')
            continue
        if n:
            s['ack']+=n
            s['buf']+=payload
            answer(p,b'','A')
            if p==21 and s['buf'].endswith(b'\r\n'):
                cmd=s['buf'].split()[0]
                s['buf']=b''
                answer(p,{b'USER':b'230 Guest',b'TYPE':b'200 Binary',b'EPSV':b'229 (|||42000|)',
                          b'RETR':b'150 Opening',b'STOR':b'150 Opening',b'QUIT':b'221 Bye'}[cmd]+b'\r\n')
                if cmd==b'RETR':
                    state[42000]['pending']=sample
                    answer(42000,sample[:512])
                    state[42000]['pending']=sample[512:]
            elif p==80 and s['buf'].endswith(b'\r\n\r\n'):
                s['pending']=sample
                answer(p,b'HTTP/1.0 200 OK\r\nContent-Length: 3072\r\n\r\n')
        elif s['pending'] and t.window>=512:
            data=s['pending'][:512]
            s['pending']=s['pending'][512:]
            answer(p,data,'PA' if s['pending'] else 'FA')
            if p==42000 and not s['pending']:answer(21,b'226 Done\r\n')

# Share the console commands with the previous network benchmark.
template=Path('netlab/bench.py').read_text()
probe=template.split('probe=r"""')[1].split('"""')[0]
ports="""
const input=fs.openSync('request','w'),output=fs.openSync('response','r');
const msg=Buffer.alloc(3);
function w5100(o,v){
    msg[0]=o;msg[1]=v===undefined?0:1;msg[2]=v||0;
    fs.writeSync(input,msg);
    if(fs.readSync(output,msg,0,1)!==1)throw Error('port disconnected');
    return msg[0];
}
"""
src=Path('tests/test-apple2js.cjs').read_text()
src=src.replace('    const io={',ports+'\n    const io={')
src=src.replace('ioSwitch(o,v) {','ioSwitch(o,v) { if(o>=164&&o<=167)return w5100(o,v);')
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
                port,wr,v=data
                if wr:
                    bus.bsd65_cs_wr(port,v)
                    if port==167:step()
                else:v=bus.bsd65_cs_rd(port)
                w.write(bytes([v]))
        assert proc.wait()==0 and uploaded==[3072,3072]
        print('PASS FTP and HTTP, two identical 3072-byte round trips')
    finally:
        if proc.poll() is None:proc.kill()
