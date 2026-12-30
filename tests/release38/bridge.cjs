let requests=0;
// Adapt the MMIO fixture to a real TCP peer. Only permit the loopback daemon.
let corrupt=false, flipAt=-1;
let peer, received=0, sent=0;
function connectDaemon(s) {
    const port=chip.readUInt16BE(s+16);
    assert.deepEqual([...chip.subarray(s+12,s+16)],[127,0,0,1]);
    assert.equal(port,18730);
    chip[s+3]=21;
    const client=require('node:net').createConnection(port,'127.0.0.1');
    peer=client;
    client.on('connect',()=>{if(peer===client)chip[s+3]=23;});
    client.on('data',data=>{
        if(peer!==client)return;
        // Fault test: 4-byte frame, 22-byte header and 4-byte token
        // precede the first literal in the six-byte test file.
        if(flipAt>=0){
            if(flipAt<data.length){
                data[flipAt]^=1;
                flipAt=-1;
                console.log('Injected one-bit literal error');
            }else flipAt-=data.length;
        }
        received+=data.length;
        console.log('RX',data.length,data.subarray(0,48).toString('hex'));
        // Keep already exposed bytes stable until RECV acknowledges them.
        if(rx[0].length) rx[0]=Buffer.concat([rx[0],data]);
        else supply(s,data);
    });
    client.on('error',e=>console.error(e.message));
    client.on('close',()=>{if(peer===client)chip[s+3]=28;});
}
function send(s,data){
    if(data.length===22) beginRx=cpu.getCycles();
    if(data.length===4 && data[0]===255 && !endRx) endRx=cpu.getCycles();
    if(data.length===22) requests++;
    console.log('TX',JSON.stringify(data.toString('latin1')));
    sent+=data.length;
    if(corrupt && data.length===22) flipAt=30;
    peer.write(data);
}
