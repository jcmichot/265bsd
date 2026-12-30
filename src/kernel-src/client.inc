/* Shared W5100 client buffers, DNS and control connection. */
#include "socket.h"
#include <stdlib.h>
#define RX ((char*)0xb000u)
#define TX ((char*)0xb100u)
#define CHUNK ((u8*)0xb200u)
#define BUF ((u8*)0xb400u)
/* Variables outside the DNS packet ($b000..$b5e3). */
#define remoteIP ((u8*)0xb600u)
#define nameServer ((u8*)0xb604u)
#define off (*(u16*)0xb608u)
#define avail (*(u16*)0xb60au)
#define xid (*(u16*)0xb60cu)
#include "resolv.inc"
static u8 sendtext(const char *s) {return sendbuf(CTRL,s,strlen(s));}
static u8 connectto(u16 s,u16 port) {
    u16 t=POLLS;
    if(!openport(s,ephemeral(),1))return 0;
    target(s,remoteIP,port);
    if(!op(s,4))return 0;
    while(--t) {
        if(rd(s+3)==0x17 || (rd(s+3)==0x1c && stable(s+38)))return 1;
        if(rd(s+2)&8)break;
    }
    return 0;
}
/* FIFO de contrôle indépendante du tampon de données FTP. */
static int getcnet(u8 wait) {
    u16 t=60000u;
    u8 state;
    while(off==avail) {
        off=0;avail=recvbuf(CTRL,CHUNK,256);
        if(avail)break;
        state=rd(CTRL+3);
        if(state==0||state==0x1c||!--t)return -1;
        if(!wait)return -2;
    }
    return CHUNK[off++];
}
static u8 netline(void) {
    u8 n=0;
    int c;
    for(;;) {
        c=getcnet(1);
        if(c<0)return 0;
        if(c==10) {RX[n]=0;return 1;}
        if(c==8||c==127) {if(n)n--;}
        else if(c>=32 && c<127) {
            if(n>=200)return 0;
            RX[n++]=c;
        }
    }
}
