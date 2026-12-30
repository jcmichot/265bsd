/* Uthernet I, CS8900A en mode 8 bits. Pile de premier plan, un pair,
 * IPv4 statique sur le réseau local. Aucun tampon résident au retour.
 * Les entiers des paquets sont en ordre réseau, les registres en LE. */
#include "lib.h"
static volatile u8 *port;
static u8 lance;
u8 __fastcall__ lanInit(u8 offset);
u8 __fastcall__ lanSend(u16 len);
u16 lanRead(void);
void __fastcall__ bindCrystal(u8 base);
void __fastcall__ csRead(u16 length);
void __fastcall__ csWrite(u16 length);
u16 __fastcall__ csSum(u8 *data, u16 length);
void __fastcall__ frameCopy(void *dst,const void *src,u16 count);
u16 __fastcall__ copySum(u8 *dst,const void *src,u16 count);
u8 frame[1520];
static u8 host[4],peer[6];
static u16 local,remote,iplen;
static u32 seq,ack;
#define ipaddr (os->ip4)
#define macaddr (os->ether)
#define iphdr (frame+14)
#define payload (frame+34)
#define metrics (os->monitor->m)

static u16 word(u8 *p){return ((u16)p[0]<<8)|p[1];}
static void put(u8 *p,u16 x){p[0]=x>>8;p[1]=x;}
static u32 longword(u8 *p){return ((u32)word(p)<<16)|word(p+2);}
static void putlong(u8 *p,u32 x){put(p,x>>16);put(p+2,x);}
static u16 checksum(u8 *p,u16 len,u32 sum){
    sum += csSum(p,len);
    while(sum>>16)sum=(sum&65535)+(sum>>16);
    return ~(u16)sum;
}
static u16 transport(u16 n){
    u32 sum=csSum(frame+26,8);
    sum+=n;
    return checksum(payload,n,sum+frame[23]);
}
static void selectPage(u16 a){port[10]=a;port[11]=a>>8;}
static void setreg(u16 a,u16 v){selectPage(a);port[12]=v;port[13]=v>>8;}
static u16 getreg(u16 a){
    u8 lo;
    selectPage(a);lo=port[12];
    return lo|((u16)port[13]<<8);
}
static u8 init(void){
    u8 i;
    port=(volatile u8 *)(0xc080+16u*(*os->cs));
    lance=REG(0x68df);
    if(lance)return lanInit(16u*(*os->cs));
    bindCrystal((u8)(u16)port);
    if(getreg(0)!=0x630e)return 0;
    for(i=0;i<6;i+=2)setreg(0x158+i,macaddr[i]|((u16)macaddr[i+1]<<8));
    setreg(0x104,0x0d00); /* trames valides, unicast local et broadcast */
    setreg(0x112,0xc0);
    return 1;
}
static u8 sendFrame(u16 len){
    u16 i=1024;
    if(len<60){memset(frame+len,0,60-len);len=60;}
    if(lance){if(!lanSend(len))return 0;}else{
    port[4]=0xc0;port[5]=0;port[6]=len;port[7]=len>>8;
    while(!(getreg(0x138)&256))if(!--i)return 0;
    csWrite(len);
    }
    metrics->netTx+=len;
    return 1;
}
static u16 receive(void){
    u8 high,low;
    u16 n;
    if(lance){n=lanRead();metrics->netRx+=n;return n;}
    if(!(getreg(0x124)&256))return 0;
    /* État et taille se lisent H puis L, le corps L puis H. */
    high=port[1];low=port[0];
    if(!(high&1))return 0;
    high=port[1];low=port[0];
    n=((u16)high<<8)|low;
    if(n<14||n>sizeof(frame))return 0;
    csRead(n);
    metrics->netRx+=n;
    return n;
}
static void ethernet(u16 type){
    memcpy(frame,peer,6);memcpy(frame+6,macaddr,6);put(frame+12,type);
}
static u8 arpRequest(void){
    memset(peer,255,6);
    ethernet(0x806);
    put(frame+14,1);put(frame+16,0x800);
    put(frame+18,0x0604);put(frame+20,1);
    memcpy(frame+22,macaddr,6);memcpy(frame+28,ipaddr,4);
    memset(frame+32,0,6);memcpy(frame+38,host,4);
    return sendFrame(42);
}
static void header(u8 proto,u16 n){
    ethernet(0x800);memset(iphdr,0,20);frame[14]=0x45;
    put(frame+16,n+20);put(frame+18,local);
    frame[22]=64;frame[23]=proto;
    memcpy(frame+26,ipaddr,4);memcpy(frame+30,host,4);
    put(frame+24,checksum(iphdr,20,0));
}
/* Accepter uniquement un paquet sans fragments et avec longueurs cohérentes.
 * Le pilote répond aussi aux requêtes ARP concernant notre adresse. */
#if defined(CS_GET) || defined(FUSE_SMB)
/* Only take() supplies scratch space, never a request awaiting replay. */
static u8 *receiveTo;
static u16 receiveLimit;
static u8 copied;
#endif
#ifdef CS_NFS
/* A datagram is accepted only after tuple, length and checksum checks.
 * The request template is separate from the reply span. */
static u8 *replyBase=(u8*)0xaf78;
static u16 udpLimit;
#endif
static u8 poll(u8 proto){
    u16 n=receive();
    if(n<42)return 0;
    if(word(frame+12)==0x806&&word(frame+14)==1&&word(frame+16)==0x800&&
       word(frame+18)==0x604&&!memcmp(frame+38,ipaddr,4)){
        if(word(frame+20)==1){
            memcpy(frame,frame+22,6);memcpy(frame+6,macaddr,6);
            memcpy(frame+32,frame+22,10);put(frame+20,2);
            memcpy(frame+22,macaddr,6);memcpy(frame+28,ipaddr,4);
            sendFrame(42);
        }else if(!proto&&word(frame+20)==2&&!memcmp(frame+28,host,4)&&
                 !memcmp(frame+32,macaddr,6)){
            memcpy(peer,frame+22,6);return 1;
        }
        return 0;
    }
    if(!proto||word(frame+12)!=0x800||frame[14]!=0x45||
       frame[23]!=proto||word(frame+20)&0x3fff||checksum(iphdr,20,0)||
       memcmp(frame+30,ipaddr,4)||memcmp(frame+26,host,4))return 0;
    iplen=word(frame+16);
    if(iplen<28||iplen>n-14)return 0;
    iplen-=20;
    if(proto==1)return !checksum(payload,iplen,0)&&!word(payload)&&
                       word(payload+4)==local&&word(payload+6)==1;
    if(word(payload)!=remote||word(payload+2)!=local)return 0;
#ifdef CS_NFS
    if(proto==17){
        u32 sum;
        if(iplen>udpLimit || word(payload+4)!=iplen)return 0;
        sum=copySum(replyBase,payload,iplen);
        if(!word(payload+6))return 1;
        sum+=iplen+17;
        return !checksum(frame+26,8,sum);
    }
    return 0;
#else
    if(proto==17)return word(payload+4)==iplen&&(!word(payload+6)||!transport(iplen));
    if(iplen<20||payload[12]<0x50)return 0;
    n=(payload[12]>>4)*4;
    if(n>iplen)return 0;
#if defined(CS_GET) || defined(FUSE_SMB)
    copied=0;
    if(receiveTo && iplen>n && iplen-n<=receiveLimit){
        /* Bytes remain uncommitted until checksum, flags and sequence
         * have all passed. A rejected packet cannot advance the cursor. */
        u32 sum=copySum(receiveTo,payload+n,iplen-n);
        sum+=csSum(frame+26,8);
        sum+=iplen+6;
        copied=1;
        return !checksum(payload,n,sum);
    }
#endif
    return !transport(iplen);
#endif
}
static u8 awaitPacket(u8 proto){
    u16 i=9000;
    do{
        if(poll(proto))return 1;
        if(REG(0xc000)==0x83){REG(0xc010)=0;return 0;}
    }while(--i);
    return 0;
}
static u8 ping(void){
    header(1,16);put(payload,0x0800);put(payload+2,0);
    put(payload+4,local);put(payload+6,1);
    memcpy(payload+8,"BSD65-IP",8);
    put(payload+2,checksum(payload,16,0));
    if(!sendFrame(50)||!awaitPacket(1))return 0;
    puts80("ICMP echo reply");return 1;
}
static void show(u8 *p,u16 n){
    while(n--){if(*p!=13)putchar(*p);p++;}
    putchar(10);
}
static u8 udp(char *s,u16 n){
    u16 sum;
    header(17,n+8);
    put(payload,local);put(payload+2,remote);put(payload+4,n+8);
    put(payload+6,0);memcpy(payload+8,s,n);
    sum=transport(n+8);put(payload+6,sum?sum:65535);
    if(!sendFrame(n+42))return 0;
    puts80("UDP sent");
    if(awaitPacket(17))show(payload+8,iplen-8);
    return 1;
}
#ifdef CS_GET
#endif
static u8 segment(u8 flags,char *s,u16 n){
    header(6,20+n);memset(payload,0,20);
    put(payload,local);put(payload+2,remote);
    putlong(payload+4,seq);putlong(payload+8,ack);
    payload[12]=0x50;payload[13]=flags;put(payload+14,1024);
#ifdef CS_GET
    if(n){
        /* TCP header is even. Fold its sum and the pseudo-header
         * together with the payload accumulated by the copier. */
        u32 sum=copySum(payload+20,s,n);
        u8 i;
        sum+=26+n;
        for(i=26;i<34;i+=2)sum+=word(frame+i);
        put(payload+16,checksum(payload,20,sum));
    }else
#else
    if(n)frameCopy(payload+20,s,n);
#endif
    put(payload+16,transport(20+n));
    return sendFrame(54+n);
}
/* Client TCP minimal pour un échange court. Garder la même séquence
 * en cas de retransmission SYN. Pas de connexion en arrière-plan. */
static u8 tcp(char *s,u16 n){
    u8 tries=3,flags,off,got=0;
    u16 bytes;
    seq=((u32)local<<16)|remote;ack=0;
    do{
        if(!segment(2,0,0))return 0;
        if(awaitPacket(6)){
            if((payload[13]&0x16)!=0x12||longword(payload+8)!=seq+1)return 0;
            ack=longword(payload+4)+1;seq++;break;
        }
    }while(--tries);
    if(!tries||!segment(16,0,0)||!segment(24,s,n))return 0;
    seq+=n;
    tries=8;
    while(tries--&&awaitPacket(6)){
        flags=payload[13];off=(payload[12]>>4)*4;
        if(flags&4)return 0;
        if(!(flags&16)||longword(payload+8)!=seq||longword(payload+4)!=ack)continue;
        bytes=iplen-off;
        if(bytes){show(payload+off,bytes);ack+=bytes;got=1;}
        if(flags&1)ack++;
        if(bytes||(flags&1)){
            if(!segment(17,0,0))return 0;
            seq++;
            if(!(flags&1)){
                if(awaitPacket(6)){
                    if((payload[13]&1)&&longword(payload+4)==ack){
                        ack++;segment(16,0,0);
                    }
                }
            }
            return got;
        }
    }
    segment(20,0,0);return 0;
}
static u8 parse(char *s,u8 *addr){
    u8 i,tmp[4];u16 v;
    for(i=0;i<4;i++){
        if(*s<'0'||*s>'9')return 0;
        v=0;
        while(*s>='0'&&*s<='9'){
            v=v*10+*s++-'0';if(v>255)return 0;
        }
        tmp[i]=v;
        if(i<3&&*s++!='.')return 0;
    }
    if(*s||!tmp[0]||tmp[0]>=224)return 0;
    memcpy(addr,tmp,4);return 1;
}
static int diagnostic(int argc,char **argv){
    char *cmd=strrchr(argv[0],'/'),*endp,*msg;
    u8 i,t,u;
    u32 p;
    cmd=cmd?cmd+1:argv[0];
    if(!*os->cs||!init())return 1;
    if(!strcmp(cmd,"ifconfig")){
        if(argc>2||(argc==2&&!parse(argv[1],ipaddr)))goto usage;
        outs(lance?"lg0 LANceGS slot ":"cs0 CS8900A slot ");dec80(*os->cs,1);outs(" inet ");
        for(i=0;i<4;i++){if(i)putchar('.');dec80(ipaddr[i],1);}
        puts80(" /24");return 0;
    }
    t=!strcmp(cmd,"tcp");u=!strcmp(cmd,"udp");
    if(!t&&!u&&strcmp(cmd,"ping")){
        puts80("cs0: use ifconfig, ping, udp or tcp");return 1;
    }
    if(argc<2||!parse(argv[1],host)||memcmp(host,ipaddr,3)||!host[3]||
       host[3]==255||host[3]==ipaddr[3])goto usage;
    local=49152u+(u16)(metrics->launches+metrics->x80)%16384;
    if(t||u){
        if(argc<4)goto usage;
        p=strtoul(argv[2],&endp,10);
        if(*endp||!p||p>65535)return 2;
        remote=p;
        msg=argv[3];
        for(i=4;i<argc;i++)argv[i][-1]=' ';
    }else if(argc!=2)goto usage;
    for(i=0;i<3;i++)if(arpRequest()&&awaitPacket(0))break;
    if(i==3){puts80("ARP timeout");return 1;}
    /* Conserver le résultat hors du drapeau Z, écrasé par LDX sur cc65. */
    if(t)i=tcp(msg,strlen(msg));
    else if(u)i=udp(msg,strlen(msg));
    else i=ping();
    if(i)return 0;
    puts80("cs0: no valid reply");return 1;
usage:
    puts80("ifconfig IP | ping IP | tcp/udp IP PORT TEXT (local /24)");return 2;
}

int program(int argc,char **argv){
    return argc>1?diagnostic(argc-1,argv+1):2;
}
