/* One foreground TCP session, with a second socket for passive FTP.
 * The packet parser checks lengths before touching the TCP header.
 * Each accepted endpoint owns its sequence state and link address. */
#include "socketview.inc"
#define CTRL 0
#define DATA 1
#define fs vol
#define text(s) os->print(s)
#define emit(c) os->put(c)
#define flush() os->refresh()
static char RX[208],TX[64];
static u8 CHUNK[1024],BUF[512];
static u16 off,avail;
typedef struct {
    u8 state,ip[4],mac[6];
    u16 src,dst;
    u32 tx,rx;
} Endpoint;
static Endpoint ep[2];
static u8 abortSession,controlEOF;

static void activeSockets(void){
    u8 i;
    for(i=0;i<2;i++)if(ep[i].state){
        endpointRow("tcp",ep[i].src,ep[i].state==1?0:ep[i].ip,ep[i].dst,
                    ep[i].state==1?"LISTEN":"ESTABLISHED");
    }
    flush();
}
static u8 interrupted(void){
    u8 keyByte=REG(0xc000);
    if(keyByte==148){REG(0xc010)=0;activeSockets();}
    if(keyByte==131){REG(0xc010)=0;abortSession=1;}
    return abortSession;
}
static u8 sendSegment(Endpoint *e,u8 flags,char *buf,u16 n){
    memcpy(host,e->ip,4);memcpy(peer,e->mac,6);
    local=e->src;remote=e->dst;seq=e->tx;ack=e->rx;
    return segment(flags,buf,n);
}
static u8 listenon(u8 id,u16 number){
    Endpoint *e=ep+id;
    if(!number||e->state)return 0;
    e->src=number;e->state=1;activeSockets();return 1;
}
static u8 incoming(void){
    u16 n=receive();
    if(n<42)return 0;
    if(word(frame+12)==0x806&&word(frame+20)==1&&
       word(frame+14)==1&&word(frame+16)==0x800&&word(frame+18)==0x604&&
       !memcmp(frame+38,ipaddr,4)){
        memcpy(frame,frame+22,6);memcpy(frame+6,macaddr,6);
        memcpy(frame+32,frame+22,10);put(frame+20,2);
        memcpy(frame+22,macaddr,6);memcpy(frame+28,ipaddr,4);
        sendFrame(42);return 0;
    }
    iplen=word(frame+16);
    if(word(frame+12)!=0x800||frame[14]!=0x45||iplen<40||iplen>n-14||
       frame[23]!=6||(word(frame+20)&0x3fff)||checksum(iphdr,20,0)||
       memcmp(frame+30,ipaddr,4))return 0;
    iplen-=20;
    return payload[12]>=80&&(payload[12]>>4)*4<=iplen&&!transport(iplen);
}
static u8 acceptone(u8 id){
    /* The EPSV channel can already have completed its handshake. */
    u16 budget=60000;
    Endpoint *e=ep+id;
    if(e->state==2)return 1;
    while(--budget&&!interrupted()){
        if(!incoming())continue;
        /* The client connects to EPSV before issuing RETR or NLST. */
        if(ep[DATA].state==1&&word(payload+2)==ep[DATA].src)e=&ep[DATA];
        else e=&ep[id];
        if(e->state!=1||word(payload+2)!=e->src||(payload[13]&23)!=2)continue;
        if(e==ep+DATA&&memcmp(frame+26,ep[CTRL].ip,4))continue;
        memcpy(e->ip,frame+26,4);memcpy(e->mac,frame+6,6);
        e->dst=word(payload);e->rx=longword(payload+4)+1;
        e->tx=*(volatile u32*)0x3e6+((u32)e->src<<16);
        if(!sendSegment(e,18,0,0))return 0;
        e->tx++;
        /* Wait for the peer to acknowledge our SYN before sending data. */
        while(--budget&&!interrupted()){
            if(!incoming()||memcmp(frame+26,e->ip,4)||word(payload)!=e->dst||
               word(payload+2)!=e->src||longword(payload+4)!=e->rx||
               longword(payload+8)!=e->tx||(payload[13]&23)!=16)continue;
            e->state=2;
            if(e==ep+id)return 1;
            break;
        }
        if(!budget)return 0;
    }
    return 0;
}
static void disconnect(u8 id){
    if(ep[id].state==2)sendSegment(ep+id,17,0,0);
    ep[id].state=0;
}
static u8 samepeer(void){return !memcmp(ep[0].ip,ep[1].ip,4);}
static u8 matches(Endpoint *e){
    return e->state==2&&word(payload)==e->dst&&word(payload+2)==e->src&&
           !memcmp(frame+26,e->ip,4);
}
static u8 sendbuf(u8 id,const void *data,u16 len){
    Endpoint *e=ep+id;
    u8 tries=3;
    u16 n;
    if(len>1024||e->state!=2)return 0;
    while(tries--){
        if(!sendSegment(e,24,(char*)data,len))return 0;
        for(n=0;n<2000&&!interrupted();n++){
            if(!incoming()||!matches(e))continue;
            if(payload[13]&4)return 0;
            if((payload[13]&16)&&longword(payload+8)==e->tx+len){
                e->tx+=len;
                /* Preserve a command carried by the ACK. */
                if(id==CTRL&&avail==off&&longword(payload+4)==e->rx){
                    u16 start=(payload[12]>>4)*4,size=iplen-start;
                    if(size&&size<=sizeof CHUNK){
                        memcpy(CHUNK,payload+start,size);off=0;avail=size;
                        e->rx+=size;sendSegment(e,16,0,0);
                    }
                }
                return 1;
            }
        }
    }
    return 0;
}
static u8 sendtext(const char *s){return sendbuf(CTRL,s,strlen(s));}
static int getcnet(u8 wait){
    Endpoint *e=ep;
    u16 start,size,budget=60000;
    while(off==avail){
        /* A FIN may accompany the last bytes of a Telnet response. */
        if(controlEOF)return -1;
        if(!budget--||interrupted())return -1;
        if(!incoming()){if(!wait)return -2;continue;}
        if(ep[DATA].state==1&&word(payload+2)==ep[DATA].src&&
           (payload[13]&23)==2&&!memcmp(frame+26,e->ip,4)){
            Endpoint *d=ep+DATA;
            memcpy(d->ip,e->ip,4);memcpy(d->mac,frame+6,6);
            d->dst=word(payload);d->rx=longword(payload+4)+1;d->tx=e->tx+65536UL;
            if(sendSegment(d,18,0,0)){d->tx++;d->state=2;}
            continue;
        }
        if(!matches(e))continue;
        if(payload[13]&4)return -1;
        if(longword(payload+4)!=e->rx){sendSegment(e,16,0,0);continue;}
        start=(payload[12]>>4)*4;size=iplen-start;
        if(size>sizeof CHUNK)return -1;
        if(size){memcpy(CHUNK,payload+start,size);off=0;avail=size;e->rx+=size;}
        if(payload[13]&1){e->rx++;controlEOF=1;}
        if(size||(payload[13]&1))sendSegment(e,16,0,0);
        if(!size&&(payload[13]&1))return -1;
    }
    return CHUNK[off++];
}
#include "transfer-app.inc"
static u8 connectClient(u16 number){
    Endpoint *e=ep;
    if(!selectHop()||!arpRequest()||!awaitPacket(0))return 0;
    memcpy(e->ip,host,4);memcpy(e->mac,peer,6);
    e->src=49152u+(metrics->launches&8191);e->dst=number;
    e->tx=*(volatile u32*)0x3e6+((u32)e->src<<16);
    if(!sendSegment(e,2,0,0)||!awaitPacket(6)||(payload[13]&23)!=18||
       longword(payload+8)!=e->tx+1)return 0;
    e->rx=longword(payload+4)+1;e->tx++;e->state=2;
    return sendSegment(e,16,0,0);
}
int program(int ac,char **av){
    u8 client,ftp,test,ok=0;
    u32 number;
    char *end;
    int pos;
    if(ac<2||!*os->cs||!ipaddr[0]||!init())return 1;
    client=!strcmp(av[1],"telnet");ftp=!strcmp(av[1],"ftpd");test=!strcmp(av[1],"listen");
    pos=client?3:2;
    if(client&&(ac<3||!parse(av[2],host)))return 2;
    if(test&&ac<4)return 2;
    if(!client&&!test&&!ftp&&strcmp(av[1],"telnetd"))return 2;
    number=ftp?21:23;
    if(ac>pos){
        number=strtoul(av[pos],&end,10);
        if(*end||!number||number>65535)return 2;
    }
    if(number<1024&&!client&&os->ids[*os->suDepth].uid)return 1;
    if(client){if(connectClient(number))ok=telnet();}
    else if(listenon(CTRL,number)&&acceptone(CTRL)){
        if(test)ok=sendtext(av[3]);
        else if(ftp)ok=ftpd();
        else ok=monitor();
    }
    disconnect(DATA);disconnect(CTRL);
    if(!ok)puts80("session ended without completion");
    return !ok;
}
