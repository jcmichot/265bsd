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
    if(reply.length)supply(s,reply);
}
function send(s,packet){relaySocket(s,chip[s]===2?'udp':'send',packet);}
