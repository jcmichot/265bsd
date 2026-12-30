// Adapt the release's W5100 ring fixture to a private, live rsync daemon.
let requests=0, peer=null, corrupt=false, flipAt=-1;
const rsyncPort=Number(process.env.RSYNC_PORT);
function connectDaemon(s) {
    const port=chip.readUInt16BE(s+16);
    assert.deepEqual([...chip.subarray(s+12,s+16)],[127,0,0,1]);
    assert.equal(port,rsyncPort);
    chip[s+3]=21;
    const client=require('node:net').createConnection(port,'127.0.0.1');
    peer=client;
    client.on('connect',()=>{if(peer===client)chip[s+3]=23;});
    client.on('data',data=>{
        if(peer!==client)return;
        // Test a damaged literal in the six-byte sample. The 4-byte frame,
        // 22-byte header and 4-byte token precede its payload.
        if(flipAt>=0){
            if(flipAt<data.length){
                data[flipAt]^=1;
                flipAt=-1;
                console.log('Injected one-bit literal error');
            }else flipAt-=data.length;
        }
        // Keep bytes exposed in the ring stable until RECV acknowledges them.
        if(rx[0].length) rx[0]=Buffer.concat([rx[0],data]);
        else supply(s,data);
    });
    client.on('error',e=>console.error(e.message));
    client.on('close',()=>{if(peer===client)chip[s+3]=28;});
}
function send(s,data){
    if(data.length===22) {
        requests++;
        if(corrupt)flipAt=30;
    }
    peer.write(data);
}
