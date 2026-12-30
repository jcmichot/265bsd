// Synchronous exchanges freeze the guest clock while the host services a request.
// Every payload still passes through the emulated 2 KiB hardware rings.
const peers=require('node:child_process').spawn(process.env.PYTHON,['-u',process.env.PEERS],
    {stdio:['pipe','pipe','inherit']});
peers.stdout._handle.setBlocking(true);
peers.stdin._handle.setBlocking(true);
let counts={};
function counter(name){counts[name]=(counts[name]||0)+1;}
function relaySocket(s,operation,packet=Buffer.alloc(0)) {
    const port=chip.readUInt16BE(s+16);
    assert.deepEqual([...chip.subarray(s+12,s+16)],[127,0,0,1]);
    const query=JSON.stringify([operation,port,packet.toString('hex')])+'\n';
    assert.equal(fs.writeSync(peers.stdin._handle.fd,query),query.length);
    let response='';
    while (!response.endsWith('\n')) {
        const buf=Buffer.alloc(8192);
        const n=fs.readSync(peers.stdout._handle.fd,buf);
        if (!n) throw Error('local relay stopped');
        response+=buf.toString('ascii',0,n);
    }
    let [reply,body]=JSON.parse(response).map(hex=>Buffer.from(hex,'hex'));
    if(operation==='udp'){
        const proc=packet.readUInt32BE(20);
        if(port===892||port===20048) {
            counter('MOUNT');
            counter('mountd:'+port);
        } else counter('NFS'+proc);
        assert.ok(reply.length+8<=2048,'NFS datagram exceeds the W5100 RX ring');
        reply=Buffer.concat([Buffer.from([127,0,0,1,port>>8,port&255,reply.length>>8,reply.length&255]),reply]);
    } else if(operation==='send'&&port===445){
        counter('SMB'+packet.readUInt16LE(16));
        if(process.env.TRACE)console.log('SMB',packet[16],reply.readUInt32LE(12).toString(16),reply.length);
    }
    if(body.length){
        counter('RETR');
        supply(1280,body);
        chip[1283]=28;
    }
    if(operation==='finish') {
        counter("STOR");
        supply(1024,reply);
    } else if(reply.length)supply(s,reply);
    if(port===80 && reply.length)chip[s+3]=28;
}
function send(s,packet){relaySocket(s,chip[s]===2?'udp':'send',packet);}

// Inclusive cycles inside V7 write and selected W5100 primitives.
// A tail jump may precede the RTS. Follow the caller's return PC and SP.
let profile=null;
function wordAt(a){return cpu.read(a)+256*cpu.read(a+1);}
function sample(pc,now){
    const p=profile;
    if(p && pc===0x51e7 && p.local && cpu.read(0x68b3) && cpu.read(0x68b4)===0 && cpu.read(0x100+((cpu.sp+2)&255))>=128)p.prefetch=(p.prefetch||0)+1;
    if(!p)return;
    if(pc===0x425d && cpu.read(0x74)===2){p.prefetch=(p.prefetch||0)+1;p.bulk=(p.bulk||0)+1;}
    if(pc===0x452e)p.links=(p.links||0)+1;
    if(pc===0x542c&&wordAt(0xf8e3)>=1078)p.syncs=(p.syncs||0)+1;
    if(pc===0x47e9 && cpu.read(0x6639)!==127){
        if(cpu.read(0x42)===2 && wordAt(0x46)===1)p.superWrites=(p.superWrites||0)+1;
        const op=cpu.read(0x42);
        if(op===2)p.writes++;
        if(op===1)p.reads++;
    }
    if(pc===0x42ef)p.commits++;
    if(p.busy){
        if(pc===p.ret && cpu.sp===p.sp){
            p[p.busy]+=now-p.start;
            p.busy=null;
        }else return;
    }
    const write=pc===p.write;
    if(!write && p.local)return;
    if(!write && pc!==p.burst && pc!==p.burst+4 &&
       pc!==0xa8b6 && pc!==0xa90d && pc!==0xa8ec && pc!==0x47c0 && pc!==0xa800)return;
    p.sp=(cpu.sp+2)&255;
    p.ret=wordAt(0x101+cpu.sp)+1;
    p.start=now;
    p.busy=write?'v7':'network';
    if(write)p.calls++;
    // cc65 fastcall: length in AX, pointer at software stack top.
    if(write && p.nullBytes){
        const {a,x}=cpu.getState(), stack=wordAt(0x80);
        const ptr=wordAt(stack), len=a+256*x;
        assert.equal(wordAt(stack+6),32769);
        assert.ok(len<=6144 && ptr+len<=0xc000);
        for(let i=0;i<len;i++)p.nullBytes.push(cpu.read(ptr+i));
    }
}
