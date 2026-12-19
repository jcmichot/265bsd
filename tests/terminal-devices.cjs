// Port-level fixtures, not a model of video timings or a TCP implementation.
const crt = new Uint8Array(16), textRAM = Buffer.alloc(4096);
let selected=0, page=0, writes=0;
const wire=[],regs=Buffer.alloc(32768);
regs[26]=regs[27]=85;
let mr=3,addr=0,tail=0;
const wiz={
    access(index,v){
        if(index===0){if(v!==undefined)mr=v===128?0:v;return mr;}
        if(index===1){if(v!==undefined)addr=(addr&255)|(v<<8);return addr>>8;}
        if(index===2){if(v!==undefined)addr=(addr&65280)|v;return addr&255;}
        const a=addr++;
        if(v===undefined)return regs[a];
        regs[a]=v;
        if(a===0x701){
            if(v===4)regs[0x703]=23;
            if(v===16)regs[0x703]=0;
            if(v===32){
                const end=regs.readUInt16BE(0x724);
                while(tail!==end){wire.push(regs[0x5800+(tail&2047)]);tail=(tail+1)&65535;}
                regs[0x702]=16;
            }
            if(v===64)regs.writeUInt16BE(regs.readUInt16BE(0x726)-1,0x726);
            regs[a]=0;
        }
        return 0;
    }
};
