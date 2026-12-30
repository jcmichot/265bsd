#define CS_GET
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
/* Control and data phases are serialized. Reuse the reply area only after
 * the FTP control reply has been consumed or the HTTP GET acknowledged. */
#define DATA_BUF ((u8*)0xa800)
#define LINE ((char*)0xa800)
static u8 command(char *verb,char *arg) {
    strcpy(LINE,verb);
    strcat(LINE,arg);
    strcat(LINE,"\r\n");
    return sendData((u8*)LINE,strlen(LINE));
}
static u8 reply(char digit){
    u16 n=0,r;
    do{
        r=take((u8*)LINE+n,2047-n);
        if(!r)return 0;
        n+=r;
    }while(n<4||LINE[n-1]!=10);
    LINE[n]=0;
    return LINE[0]==digit && LINE[3]==' ';
}
static u8 download(u8 http){
    u16 n,used=0,batch=4096;
    char *start,*len,*end;
    u32 expected=0;
    u8 headers=http;
    u8 *data=DATA_BUF;
    while(!ended){
        n=take(data+used,6143-used-(data-DATA_BUF));
        if(broken)return 0;
        used+=n;
        if(headers){
            DATA_BUF[used]=0;
            start=strstr((char*)DATA_BUF,"\r\n\r\n");
            if(!start){if(used>2048)return 0;continue;}
            if(strncmp((char*)DATA_BUF,"HTTP/1.",7)||strncmp((char*)DATA_BUF+8," 200 ",5))return 0;
            len=strstr((char*)DATA_BUF,"\r\nContent-Length: ");
            if(!len||len>=start)return 0;
            expected=strtoul(len+18,&end,10);
            if(*end!=13)return 0;
            start+=4;
            used-=start-(char*)DATA_BUF;
            /* Keep the first body fragment in place until the first flush. */
            data=(u8*)start;
            if(data-DATA_BUF>512){memmove(DATA_BUF,data,used);data=DATA_BUF;}
            headers=0;
        }
        /* V7 reserves up to ten blocks per append. Retain the old
         * threshold while headers still occupy part of the window.
         * The advertised TCP window is 1024 bytes. */
        if(data==DATA_BUF)batch=5120;
        if(used>=batch){
            if(!chunk(data,batch))return 0;
            used-=batch;
            if(used)frameCopy(DATA_BUF,data+batch,used);
            data=DATA_BUF;
        }
    }
    return !headers&&chunk(data,used)&&(!http||position==expected);
}
static u8 upload(void){
    u32 length=vol->size(dest);
    u16 n;
    while(position<length){
        n=vol->read(dest,position,DATA_BUF,1024);
        if(!n||n>1024||!sendData(DATA_BUF,n)||!retryPacket()||
           longword(payload+8)!=seq||payload[13]!=16)return 0;
        outstanding=0;
        position+=n;
    }
    return 1;
}
static u8 transfer(char **args){
    u32 cmdSeq,cmdAck,dataSeq,dataAck,portNumber;
    char *p,*end;
    u8 sending=!strcmp(args[2],"put"),ok;
    if(!strcmp(args[2],"http")){
        if(!dial(80))return 0;
        strcpy(LINE,"GET /");strcat(LINE,args[3]);
        strcat(LINE," HTTP/1.0\r\nConnection: close\r\n\r\n");
        return sendData((u8*)LINE,strlen(LINE))&&download(1);
    }
    if(!sending&&strcmp(args[2],"ftp"))return 0;
    if(!dial(21)||!reply('2')||!command("USER ","anonymous")||!reply('3')||
       !command("PASS ","apple@local")||!reply('2')||
       !command("TYPE ","I")||!reply('2')||!command("EPSV","")||!reply('2'))return 0;
    p=strstr(LINE,"(|||");
    if(!p)return 0;
    portNumber=strtoul(p+4,&end,10);
    if(!portNumber||portNumber>65535||*end!='|')return 0;
    cmdSeq=seq;cmdAck=ack;
    local++;
    if(!dial((u16)portNumber))return 0;
    dataSeq=seq;dataAck=ack;
    remote=21;local--;seq=cmdSeq;ack=cmdAck;
    if(!command(sending?"STOR ":"RETR ",args[3])||!reply('1'))return 0;
    cmdSeq=seq;cmdAck=ack;
    local++;remote=portNumber;
    seq=dataSeq;ack=dataAck;
    ok=sending?upload():download(0);
    if(!segment(17,0,0)||!ok)return 0;
    remote=21;local--;seq=cmdSeq;ack=cmdAck;ended=0;
    return reply('2');
}
/* Only numeric IPv4 peers on the directly connected /24. No overwrite. */
int program(int argc,char **argv){
    u8 ok;
    if(argc!=5||!*os->cs||!parse(argv[1],host)||memcmp(host,ipaddr,3)||
       !host[3]||host[3]==255||!memcmp(host,ipaddr,4)||strlen(argv[3])>80||
       strlen(argv[2])>80||!init())return 1;
    local=49152u+(u16)(metrics->launches+metrics->x80)%8192;
    if(!arpRequest()||!awaitPacket(0))return 1;
    dest=vol->find(argv[4]);
#ifdef CS_GET
    if(!strcmp(argv[2],"put")){if(!dest)return 1;}
    else
#endif
    if(!strcmp(argv[4],"/dev/null"))dest=32769u;
    else {if(dest)return 1;dest=vol->create(argv[4],0);}
    if(!dest)return 1;
    ok=transfer(argv);
#ifndef CS_NFS
    if(ack)segment(17,0,0);
#endif
    if(!ok){if(dest!=32769u && strcmp(argv[2],"put"))vol->unlink(argv[4],0);puts80("CS ERROR");return 1;}
    puts80("CS OK");
    return 0;
}
