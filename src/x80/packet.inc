#include "stream.h"
static u8 started;
static u8 transmit(Stream *s,u8 flags,void *buf,u16 n){
    memcpy(host,s->ip,4);
    memcpy(peer,s->mac,6);
    local=s->src;remote=s->dst;
    seq=s->tx;ack=s->rx;
    return segment(flags,buf,n);
}
static u8 dial4(Stream *s,u16 number){
    u8 attempts=3;
    memcpy(host,remoteIP,4);
    if(!selectHop()||!arpRequest()||!awaitPacket(0))return 0;
    memcpy(s->ip,host,4);memcpy(s->mac,peer,6);
    s->src=49152u+(++serialPort&16383);s->dst=number;
    s->tx=*(volatile u32*)0x3e6+((u32)s->src<<16);
    do {
        if(!transmit(s,2,0,0))return 0;
        if(awaitPacket(6)&&(payload[13]&23)==18&&longword(payload+8)==s->tx+1)break;
    } while(--attempts);
    if(!attempts)return 0;
    s->rx=longword(payload+4)+1;s->tx++;s->state=2;
    return transmit(s,16,0,0);
}
/* Service both connections during a wait. In particular, a 226 reply
 * can arrive while a data segment is still queued on the second port. */
static u8 pump(Stream *waiting,u16 sent){
    Stream *s=streams;
    u16 n,start;
    u8 flags,matched;
    if(!incoming())return 0;
#ifdef FTP_CLIENT
    if(word(payload+2)!=s->src)s++;
#endif
    if(!s->state||word(payload+2)!=s->src||memcmp(frame+26,s->ip,4))return 0;
    flags=payload[13];
    if(s->state==1){
        if((flags&23)!=2)return 0;
        s->dst=word(payload);s->rx=longword(payload+4)+1;
        s->tx=streams->tx+65536UL;
        if(transmit(s,18,0,0)){s->tx++;s->state=3;}
        return 0;
    }
    if(word(payload)!=s->dst)return 0;
    if(flags&4){s->state=0;return 0;}
    if(!(flags&16))return 0;
    matched=s==waiting&&longword(payload+8)==s->tx+sent;
    if(s->state==3){
        if(longword(payload+8)!=s->tx)return 0;
        s->state=2;
    }
    if(matched)s->tx+=sent;
    start=(payload[12]>>4)*4;n=iplen-start;
    if(n||(flags&1)){
        if(longword(payload+4)==s->rx&&n<=sizeof s->bytes&&s->pos==s->end){
            if(n)memcpy(s->bytes,payload+start,n);
            s->pos=0;s->end=n;s->rx+=n;
            if(flags&1){s->fin=1;s->rx++;}
        }
        transmit(s,16,0,0);
    }
    return matched;
}
u16 packet(u8 op,u8 id,void *buf,u16 n){
    Stream *s=streams+id;
    u16 budget=24000;
    u8 retries=3;
    if(!started){
        if(!*os->cs||!ipaddr[0]||!init())return 0;
        started=1;
    }
    if(op==CLOSE4){
        if(s->state==2)transmit(s,17,0,0);
        s->state=0;return 1;
    }
    if(op==OPEN4||op==LISTEN4){
        s->state=s->pos=s->end=s->fin=0;
        if(op==OPEN4)return dial4(s,n);
        memcpy(s->ip,streams->ip,4);memcpy(s->mac,streams->mac,6);
        s->src=n;s->state=1;return 1;
    }
    if(op==SEND4){
        while(retries--&&s->state==2){
            if(!transmit(s,24,buf,n))return 0;
            for(budget=3000;budget&&s->state;budget--)
                if(pump(s,n))return 1;
        }
        return 0;
    }
    while(s->state&&budget--){
        if(op==ACCEPT4&&s->state==2)return 1;
        if(s->fin||s->end>s->pos)break;
        if(REG(0xc000)==131){REG(0xc010)=0;return 0;}
        pump(s,0);
    }
    return s->end-s->pos;
}
