/* Deux sockets W5100 de 2 Kio chacune. Base 0400 pour le contrôle,
 * 0500 pour les données FTP. Les octets de paquets restent dans l'overlay. */
#include "sys.h"
extern u8 ip[],mask[],gw[],mac[],slot;
extern u16 source;
extern char *cursor;
void dotted(const u8 *a);
u8 parseip(u8 *out);
u8 decimal(u16 max,u16 *v);
u8 init(void);
u8 rd(u16 a);
void wr(u16 a,u8 value);
void block(u16 a,const u8 *p,u8 n);
u16 word(u16 a);
u16 stable(u16 a);
void putword(u16 a,u16 value);
#define CTRL 0x400
#define DATA 0x500
#define POLLS 12000u
#define PACKET ((u8*)0xb000u)
static u8 op(u16 s,u8 code) {
    u16 n=POLLS;
    wr(s+1,code);
    while(--n) if(!rd(s+1)) return 1;
    return 0;
}
static u8 openport(u16 s,u16 port,u8 proto) {
    op(s,16);wr(s+2,255);wr(s,proto);putword(s+4,port);
    return op(s,1)&&rd(s+3)==(proto==2?0x22:0x13);
}
static void target(u16 s,u8 *peer,u16 port) {
    block(s+12,peer,4);putword(s+16,port);
}
void rxBurst(u16 address,void *buffer,u16 length);
void txBurst(u16 address,const void *buffer,u16 length);
static u8 sendbuf(u16 s,const void *data,u16 n) {
    const u8 *p=data;
    u16 addr=0x4000+(s-CTRL)*8,ptr,t=POLLS;
    u8 flags;
    if(!n||n>2048) return 0;
    while(stable(s+32)<n) if(!--t)return 0;
    ptr=word(s+36);
    txBurst(addr+(ptr&2047),p,n);ptr+=n;
    putword(s+36,ptr);wr(s+2,24);
    if(!op(s,32)) return 0;
    t=POLLS;
    while(--t) {
        flags=rd(s+2);
        if(flags&8) return 0;
        if(flags&16) return 1;
    }
    return 0;
}
static u16 recvbuf(u16 s,void *data,u16 cap) {
    u8 *p=data;
    u16 addr=0x6000+(s-CTRL)*8,ptr,n=stable(s+38);
    if(n>cap)n=cap;
    if(!n)return 0;
    ptr=word(s+40);
    rxBurst(addr+(ptr&2047),p,n);ptr+=n;
    putword(s+40,ptr);
    return op(s,64)?n:0;
}
#ifndef NFS_ONLY
static u16 ephemeral(void) {
    u16 v=source++;
    if(!source)source=49152u;
    return v;
}

#endif
