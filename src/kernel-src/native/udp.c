/* Client UDP de premier plan. Une seule trame, aucun routage, aucune
 * fragmentation. Le code MOS n'appelle pas le noyau pendant la transaction. */
#include "cs.c"
#define localIP ((const u8*)local4)
#define args (*(const char * volatile *)0x9e0a)
#define remote ((u8*)0x9e10)
#define localMAC ((const u8*)local6)
static const u8 local4[]={192,0,2,65}, peer[]={192,0,2,1};
static const u8 local6[]={2,0x65,2,0,0,0x65};
static const u8 all[]={255,255,255,255,255,255};
static void copy(u8 *dst,const u8 *src,u16 n){
    while(n--) *dst++=*src++;
}
static u8 equal(const u8 *a,const u8 *b,u16 n){
    while(n--) if(*a++!=*b++) return 0;
    return 1;
}
static u16 get(u8 i){return (u16)frame[i]<<8|frame[i+1];}
static void put(u8 i,u16 v){frame[i]=v>>8;frame[i+1]=v;}
static u16 checksum(u16 sum,const u8 *p,u16 n){
    while(n){
        u16 x=(u16)*p++<<8;
        if(--n){x|=*p++;--n;}
        u16 prev=sum;
        sum+=x;
        if(sum<prev)sum++;
    }
    return ~sum;
}
static u16 udpChecksum(u16 n){
    u16 pseudo=~checksum(n+17,frame+26,8);
    return checksum(pseudo,frame+34,n);
}
static u8 send(u16 n){
    length=n;
    for(u8 attempt=0;attempt<8;attempt++){
        command=2;
        service();
        if(command!=0xfe)break;
    }
    return command==0;
}
static void ethernet(const u8 *dst,u16 type){
    copy(frame,dst,6);copy(frame+6,localMAC,6);put(12,type);
}
static u8 arp(u8 op,const u8 *dest,const u8 *ip){
    ethernet(dest,0x0806);
    put(14,1);put(16,0x0800);put(18,0x0604);put(20,op);
    copy(frame+22,localMAC,6);copy(frame+28,localIP,4);
    for(u8 i=0;i<6;i++)frame[32+i]=op==1?0:dest[i];
    copy(frame+38,ip,4);
    return send(42);
}
static u8 udpSend(const u8 *payload,u16 n){
    ethernet(remote,0x0800);
    put(14,0x4500);put(16,28+n);put(18,0x6502);put(20,0x4000);
    put(22,0x4011);put(24,0);
    copy(frame+26,localIP,4);copy(frame+30,peer,4);
    put(24,checksum(0,frame+14,20));
    put(34,49165);put(36,6502);put(38,8+n);put(40,0);
    copy(frame+42,payload,n);
    u16 check=udpChecksum(8+n);
    put(40,check?check:65535);
    return send(42+n);
}
/* Reject options, fragments and lengths outside the actual Ethernet frame.
 * Accept a zero UDP checksum as permitted in IPv4. */
static u8 echo(const u8 *payload,u16 n){
    if(length<42+n || !equal(frame,localMAC,6) || !equal(frame+6,remote,6)
       || get(12)!=0x800 || frame[14]!=0x45 || get(16)!=28+n
       || (get(20)&0xbfff) || !frame[22] || frame[23]!=17
       || !equal(frame+26,peer,4) || !equal(frame+30,localIP,4)
       || checksum(0,frame+14,20) || get(34)!=6502 || get(36)!=49165
       || get(38)!=8+n || (get(40)&&udpChecksum(8+n)))return 0;
    return equal(frame+42,payload,n);
}
static u8 poll(const u8 *payload,u16 n){
    for(u16 i=0;i<3000;i++){
        command=3;
        service();
        if(command)continue;
        if(length>=42 && get(12)==0x806 && get(14)==1 && get(16)==0x800
           && get(18)==0x604 && equal(frame+38,localIP,4)
           && equal(frame+6,frame+22,6) && !(frame[6]&1)){
            if(get(20)==1){
                u8 from[10];copy(from,frame+22,10);
                arp(2,from,from+6);
            }else if(!payload && get(20)==2 && equal(frame+28,peer,4)
                     && equal(frame,localMAC,6)&&equal(frame+32,localMAC,6)){
                copy(remote,frame+22,6);
                return 1;
            }
        }else if(payload && echo(payload,n))return 1;
    }
    return 0;
}
__attribute__((section(".entry"),used))
u8 client(void){
    const u8 *data=(const u8*)args;
    if(!data||!*data)data=(const u8*)"2.65BSD";
    u16 n=0;
    while(n<128 && data[n])n++;
    if(n==128)return 4;
    copy(mac,localMAC,6);
    command=1;service();
    if(command)return 1;
    if(!arp(1,all,peer)||!poll(0,0))return 2;
    if(!udpSend(data,n)||!poll(data,n))return 3;
    return 0;
}
