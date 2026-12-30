// One frame per acknowledgement. The guest runs IP, TCP/UDP and the
// application protocol. The host peer translates only at the socket edge.
const stacks=new Map();
const injected=new Set();
let passive, completion, activate;
function answer(c,data,flags=16) {
    const tcp=c.proto===6;
    const h=tcp?20:8;
    const len=h+data.length;
    const b=Buffer.alloc(Math.max(60,34+len));
    const t=b.subarray(34,34+len);
    c.original.copy(b,0,6,12);
    b.set([2,3,4,5,6,7,8,0,69],6);
    b.writeUInt16BE(20+len,16);
    b[22]=64;b[23]=c.proto;
    c.original.copy(b,26,30,34);
    c.original.copy(b,30,26,30);
    b.writeUInt16BE(sum(b.subarray(14,34)),24);
    t.writeUInt16BE(c.port);t.writeUInt16BE(c.local,2);
    if(tcp){
        t.writeUInt32BE(c.seq,4);t.writeUInt32BE(c.ack,8);
        t[12]=80;t[13]=flags;t.writeUInt16BE(4096,14);
        c.seq=(c.seq+data.length+((flags&3)?1:0))>>>0;
    }else t.writeUInt16BE(len,4);
    data.copy(t,h);
    const pseudo=Buffer.concat([b.subarray(26,34),Buffer.from([0,c.proto,len>>8,len&255]),t]);
    t.writeUInt16BE(sum(pseudo)||65535,tcp?16:6);
    // Queue one damaged datagram and one damaged continuation of an
    // SMB READ before the corresponding intact wire frames. Neither
    // failure should be visible in the file or move the TCP cursor.
    if(process.env.CORRUPT && !injected.has(c.port)){
        if((c.port===2049 && data.length>=1024) ||
           (c.port===445 && data.length===1024 && c.startedRead)){
            const bad=Buffer.from(b);
            bad[34+h+500]^=128;
            cs.rx.push(1,0,bad.length>>8,bad.length&255,...bad);
            injected.add(c.port);
            counter(c.port===445?'badSMB':'badNFS');
        }
        if(c.port===445 && data.length===1024)c.startedRead=true;
    }
    // Inject a damaged copy before the valid second HTTP segment.
    // The guest must discard the copy without advancing its ACK.
    if(process.env.LOSS && c.port===80 && data.length && !damaged &&
       t.readUInt32BE(4)===123456+1+1024 && c.firstAccepted){
        const bad=Buffer.from(b);
        bad[54]^=1;
        cs.rx.push(1,0,bad.length>>8,bad.length&255,...bad);
        damaged=true;
        counter("badChecksum");
    }
    if(c.port===80 && data.length && t.readUInt32BE(4)===123457)c.firstAccepted=true;
    cs.rx.push(1,0,b.length>>8,b.length&255,...b);
    counter('framesRx');
}
let damaged=false,lostSyn=false,future=false,lostRequest=false;
function drain(c){
    if(!c.pending.length)return;
    const piece=c.pending.subarray(0,1024);
    c.pending=c.pending.subarray(piece.length);
    answer(c,piece,c.close&&!c.pending.length?25:24);
}
cs.respond=function(b){
    counter('framesTx');
    if(b[13]===6)return Crystal.prototype.respond.call(this,b);
    assert.equal(sum(b.subarray(14,34)),0);
    const proto=b[23], len=b.readUInt16BE(16)-20;
    const t=b.subarray(34,34+len);
    const port=t.readUInt16BE(2),local=t.readUInt16BE();
    assert.equal(sum(Buffer.concat([b.subarray(26,34),Buffer.from([0,proto,len>>8,len&255]),t])),0);
    assert.deepEqual([...b.subarray(30,34)],[127,0,0,1]);
    if(proto===17){
        counter('UDP'+port);
        return answer({original:b,proto,port,local},relay(port,'udp',t.subarray(8))[0]);
    }
    const flags=t[13], data=t.subarray(20);
    const ack=(t.readUInt32BE(4)+data.length+((flags&3)?1:0))>>>0;
    if(flags===2){
        if(process.env.LOSS&&port===80&&!lostSyn){lostSyn=true;counter("lostSyn");return;}
        const c={original:b,proto,port,local,seq:123456,ack,pending:relay(port,'connect')[0]};
        stacks.set(port,c);
        if(port!==80&&port!==21&&port!==445)passive=c;
        return answer(c,Buffer.alloc(0),18);
    }
    const c=stacks.get(port);
    assert.equal(t.readUInt32BE(8),c.seq);
    c.ack=ack;
    if(flags&1){
        if(c===passive){
            const ctrl=stacks.get(21);
            ctrl.pending=completion||relay(port,'finish')[0];
            completion=null;drain(ctrl);
        }
        return;
    }
    if(!data.length){
        if(activate&&port===21){activate=false;return drain(passive);}
        return drain(c);
    }
    if(process.env.LOSS&&port===80&&!lostRequest){lostRequest=true;counter("lostRequest");return;}
    const [reply,body]=relay(port,'send',data);
    if(c===passive)return answer(c,Buffer.alloc(0));
    c.pending=reply;
    if(port===80)c.close=true;
    if(process.env.LOSS&&port===80&&!future){
        future=true;counter("future");const saved=c.seq;c.seq+=1024;
        answer(c,reply.subarray(1024,2048),24);c.seq=saved;return;
    }
    if(body.length){
        const split=reply.indexOf('\r\n')+2;
        completion=reply.subarray(split);
        c.pending=reply.subarray(0,split);
        passive.pending=body;passive.close=true;activate=true;
    }
    drain(c);
};
