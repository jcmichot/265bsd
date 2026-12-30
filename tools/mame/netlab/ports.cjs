// Port access only. The companion process runs the hardware socket commands.
const requestFd=fs.openSync('request','w'), replyFd=fs.openSync('response','r');
let modeReg=0,ptrReg=0;
const wiz=Buffer.alloc(32768);
function readReply(size){
    const b=Buffer.alloc(size);
    for(let i=0;i<size;){
        const n=fs.readSync(replyFd,b,i,size-i);
        if(!n)throw Error('Bridge stopped');
        i+=n;
    }
    return b;
}
function exchange(base){
    const i=(base-1024)>>8,tx=16384+i*2048;
    fs.writeSync(requestFd,Buffer.concat([Buffer.from([i]),wiz.subarray(base,base+48),
        wiz[base+1]===32?wiz.subarray(tx,tx+2048):Buffer.alloc(0)]));
    const reply=readReply(50);
    reply.copy(wiz,base,0,48);
    const data=readReply(reply.readUInt16BE(48)),pos=reply.readUInt16BE(40);
    for(let j=0;j<data.length;j++)wiz[24576+i*2048+((pos+j)&2047)]=data[j];
}
function w5100(o,v){
    const write=v!==undefined;
    if(o===164){if(write)modeReg=v&127;return modeReg;}
    if(o===165){if(write)ptrReg=(ptrReg&255)|(v<<8);return ptrReg>>8;}
    if(o===166){if(write)ptrReg=(ptrReg&65280)|v;return ptrReg&255;}
    const a=ptrReg,base=a&0xff00;
    if(modeReg&2)ptrReg=(a+1)&65535;
    if(base===1024||base===1280){
        if(write&&a===base+2){wiz[a]&=~v;return 0;}
        if(write&&a===base+1){wiz[a]=v;exchange(base);return 0;}
        if(!write&&a===base+38&&!wiz.readUInt16BE(a)&&[23,34].includes(wiz[base+3]))exchange(base);
    }
    if(write)wiz[a]=v;
    return wiz[a]||0;
}
