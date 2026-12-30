/* One foreground connection. Cumulative ACKs, bounded retries.
 * No IP fragmentation. The CS FIFO is drained before acknowledging. */
static u16 dest;
static u32 position;
static u8 chunk(u8 *data,u16 n){
    if(n && vol->write(dest,position,data,n)!=n)return 0;
    position+=n;
    return 1;
}
#ifndef CS_NFS
static u8 ended,broken;
/* Stop-and-wait. A request stays in the caller buffer until the first
 * valid reply. No second 1460-byte allocation on the 128 KiB target. */
static u8 *requestBuf;
static u16 outstanding;
static u8 retryPacket(void){
    u8 attempts=3;
    while(attempts--){
        if(awaitPacket(6))return 1;
        if(!attempts)break;
        seq-=outstanding;
        if(!segment(outstanding?24:16,(char*)requestBuf,outstanding))return 0;
        seq+=outstanding;
    }
    return 0;
}
static u8 dial(u16 portNumber){
    u8 attempts=3;
    outstanding=0;
    remote=portNumber;
    seq=((u32)local<<16)+metrics->launches;
    ack=0;
    ended=broken=0;
    while(attempts--){
        if(!segment(2,0,0))return 0;
        if(awaitPacket(6))break;
        if(!attempts)return 0;
    }
    if((payload[13]&23)!=18||
        longword(payload+8)!=seq+1)return 0;
    seq++;
    ack=longword(payload+4)+1;
    return segment(16,0,0);
}
static u8 sendData(u8 *p,u16 n){
    if(n>1460||!segment(24,(char*)p,n))return 0;
    requestBuf=p;outstanding=n;
    seq+=n;
    return 1;
}
/* Returns one payload in full. An ACK-only segment consumes no bytes. */
static u16 take(u8 *out,u16 capacity){
    u16 off,n;
    u8 flags,budget=12;
    while(!ended && budget--){
#if defined(CS_GET) || defined(FUSE_SMB)
        receiveTo=outstanding?0:out;
        receiveLimit=capacity;
        flags=retryPacket();
        receiveTo=0;
        if(!flags)break;
#else
        if(!retryPacket())break;
#endif
        flags=payload[13];
        if((flags&22)!=16)break;
        if(longword(payload+4)!=ack||longword(payload+8)!=seq){
            /* Discard duplicates and future data. Ask for the gap. */
            if(!segment(16,0,0))break;
            continue;
        }
        outstanding=0;
        off=(payload[12]>>4)*4;
        n=iplen-off;
        if(n>capacity)break;
#if defined(CS_GET) || defined(FUSE_SMB)
        if(!copied)
#endif
        if(n)frameCopy(out,payload+off,n);
        ack+=n;
        if(flags&1){ended=1;ack++;}
        if(n||ended){
            if(!segment(16,0,0))break;
            return n;
        }
    }
    if(!ended)broken=1;
    return 0;
}
#endif
