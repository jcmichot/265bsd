/* The W5100 ring is 2 KiB. Only close a V7 batch at 4 KiB or FIN.
 * Control FIFO and connection state live above the staging buffer. */
#define BATCH ((u8*)0xae00)
#define UNKNOWN 0xffffffffUL
static u8 transmit(u16 ino){
    u32 pos=0,len=fs->size(ino);
    u16 n;
    while(pos<len){
        n=fs->read(ino,pos,BATCH,4096);
        if(!n||n>4096)return 0;
        if(!sendbuf(DATA,BATCH,n>2048?2048:n))return 0;
        if(n>2048&&!sendbuf(DATA,BATCH+2048,n-2048))return 0;
        pos+=n;
    }
    return 1;
}
static u8 receiveFile(u16 socket,u16 ino,u32 expected){
    u16 held=0,t=POLLS,n;
    u32 pos=0;
    if(socket==CTRL&&avail>off){
        held=avail-off;
        memcpy(BATCH,CHUNK+off,held);
        off=avail;
    }
    for(;;){
        n=recvbuf(socket,BATCH+held,4096-held);
        if(n){
            t=POLLS;
            held+=n;
            if(held<4096)continue;
        }else{
            if(!--t)return 0;
            if(rd(socket+3)!=28||stable(socket+38))continue;
        }
        if(pos+held>expected)return 0;
        if(held&&fs->write(ino,pos,BATCH,held)!=held)return 0;
        pos+=held;
        if(!n)return expected==UNKNOWN||pos==expected;
        held=0;
    }
}
