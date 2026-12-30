/* One foreground connection. Stop on out-of-order data or timeout.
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
static u8 dial(u16 portNumber){
    remote=portNumber;
    seq=((u32)local<<16)+metrics->launches;
    ack=0;
    ended=broken=0;
    if(!segment(2,0,0)||!awaitPacket(6)||(payload[13]&23)!=18||
        longword(payload+8)!=seq+1)return 0;
    seq++;
    ack=longword(payload+4)+1;
    return segment(16,0,0);
}
static u8 sendData(u8 *p,u16 n){
    if(n>1460||!segment(24,(char*)p,n))return 0;
    seq+=n;
    return 1;
}
/* Returns one payload in full. An ACK-only segment consumes no bytes. */
static u16 take(u8 *out,u16 capacity){
    u16 off,n;
    u8 flags;
    while(!ended && awaitPacket(6)){
        flags=payload[13];
        if((flags&22)!=16||longword(payload+4)!=ack||
           longword(payload+8)!=seq)break;
        off=(payload[12]>>4)*4;
        n=iplen-off;
        if(n>capacity)break;
        if(n)memcpy(out,payload+off,n);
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
