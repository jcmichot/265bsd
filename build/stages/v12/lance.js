// Slot-5 LAN91C96 subset. Reuse only peer frame generation from Crystal.
// No CS8900A registers are exposed. A completion is immediate in this model.
class Lance extends Crystal {
    bank=0; file=Buffer.alloc(64); fifo=[]; allocated=false;
    access(i,v){
        const address=this.bank*16+i;
        if(i===15)return 0x33;
        if(i===14){
            if(v!==undefined)this.bank=v&7;
            return 0x30|this.bank;
        }
        if(this.bank===3&&i===10)return 0x46;
        if(this.bank===3&&i===11)return 0x33;
        if(this.bank===2){
            if(i===12)return (this.rx.length?1:0)|(this.allocated?8:0);
            if(i===3&&v===undefined){this.allocated=false;return 0;}
            if(i===0){
                if(v===undefined)return 0;
                switch(v&224){
                case 32:this.allocated=true;break;
                case 64:this.allocated=false;this.rx=[];break;
                case 128:this.fifo=[];break;
                case 192:{
                    const b=Buffer.from(this.tx);
                    assert.equal(b.readUInt16LE(2),b.length);
                    const n=b.length-((b.at(-1)&32)?5:6);
                    assert.ok(n>=60&&n<=1520);
                    this.respond(Buffer.from(b.subarray(4,4+n)));
                    break;
                }}
                return 0;
            }
            if(i===7&&v!==undefined){
                if(v===224){
                    assert.ok(this.rx.length>=4);
                    const n=(this.rx[2]<<8)|this.rx[3];
                    const size=n+6-(n&1);
                    this.rx.splice(0,4);
                    this.fifo=[0,(n&1)*16,size&255,size>>8,...this.rx.splice(0,n)];
                }else if(v===64)this.tx=[];
            }
            if(i===8){
                if(v===undefined){assert.ok(this.fifo.length);return this.fifo.shift();}
                this.tx.push(v);return 0;
            }
        }
        if(v!==undefined)this.file[address]=v;
        return this.file[address];
    }
}
