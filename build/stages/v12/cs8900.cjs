// Slot-5 loopback peer for the release's --crystal scenario.
const assert=require('node:assert/strict');
function sum(bytes) {
    let v=0;
    for(let i=0;i<bytes.length;i+=2)v+=bytes[i]*256+(bytes[i+1]||0);
    while(v>65535)v=(v&65535)+(v>>>16);
    return 65535-v;
}
function swap(b,a,c,n){
    const t=Buffer.from(b.subarray(a,a+n));
    b.copy(b,a,c,c+n);t.copy(b,c);
}
class Crystal {
    sent=[]; regs=Buffer.alloc(16); pp=Buffer.alloc(4096);
    rx=[]; tx=[];
    constructor(){this.pp.writeUInt16LE(0x630e);this.pp[0x139]=1;}
    access(i,v){
        const p=this.regs.readUInt16LE(10)&4095;
        if(i<=1){
            if(v===undefined)return this.rx.shift()||0;
            this.tx.push(v);
            if(this.tx.length===this.regs.readUInt16LE(6)){
                this.respond(Buffer.from(this.tx));this.tx=[];
            }
        } else if(i===12||i===13){
            this.pp[0x125]=this.rx.length?1:0;
            if(v===undefined)return this.pp[p+i-12];
            this.pp[p+i-12]=v;
        } else if(v===undefined)return this.regs[i];
        else this.regs[i]=v;
        return 0;
    }
    respond(b){
        swap(b,0,6,6);b.set([2,3,4,5,6,7],6);
        if(b[13]===6){
            this.sent.push('arp');b[21]=2;
            swap(b,22,32,10);b.copy(b,22,6,12);
        } else {
            assert.equal(sum(b.subarray(14,34)),0);
            swap(b,26,30,4);
            const n=b.readUInt16BE(16)-20;
            const data=b.subarray(34,34+n);
            const proto=b[23];
            const pseudo=proto===1?Buffer.alloc(0):Buffer.concat([b.subarray(26,34),Buffer.from([0,proto,n>>8,n&255])]);
            const check=()=>sum(Buffer.concat([pseudo,data]));
            assert.equal(check(),0);
            let off=2;
            if(proto===1){this.sent.push('icmp');data[0]=0;}
            else {
                swap(data,0,2,2);
                if(proto===17){this.sent.push('udp');off=6;}
                else {
                    off=16;
                    const flags=data[13];
                    this.sent.push('tcp'+flags);
                    if(flags!==2&&flags!==24)return;
                    const seq=data.readUInt32BE(4);
                    data.writeUInt32BE(flags===2?100:101,4);
                    data.writeUInt32BE((seq+(flags===2?1:n-20))>>>0,8);
                    data[13]=flags===2?18:25;
                }
            }
            data.writeUInt16BE(0,off);data.writeUInt16BE(check(),off);
        }
        this.rx.push(1,0,b.length>>8,b.length&255,...b);
    }
}
module.exports={Crystal};
