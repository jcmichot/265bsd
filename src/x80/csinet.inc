/* IPv4 configuration and resolver overlay. The packet buffer and the
 * two physical drivers are shared with csdiag, not resident in the kernel. */
#include <stdlib.h>
#define EQ(a,b) (!strcmp((a),(b)))
#define DNSFILE "/etc/resolv.conf"
#define body (frame+42)
#define gateway (ipaddr+4)
#define maskip (ipaddr+8)
#define sequence (*(u16*)0x6566)
static u8 offer[4],server[4],netmask[4],router[4],resolver[4],answer[4];
static u16 transaction;
static char numberbuf[16];
#ifdef PING_LOOP
/* Reading resolv.conf finishes before ARP or DNS can use the frame. */
#define conf ((char*)frame)
#else
static char line[160],conf[512];
#endif

static int problem(char *msg)
{
    outs(*os->monitor->slot?"ue0:":lance?"lg0:":"cs0:");
    putchar(' '); puts80(msg);
    return 1;
}

static char *formatIP(u8 *p)
{
    u8 i;
    char *s=numberbuf;
    for(i=0;i<4;i++){
        if(i)*s++='.';
        utoa(p[i],s,10);
        s+=strlen(s);
    }
    return numberbuf;
}

#ifndef ICMP_TOOLS
static u8 writeDNS(void)
{
    u16 ino,n;
    strcpy(line,"nameserver ");
    strcat(line,formatIP(resolver));
    strcat(line,"\n");
    n=strlen(line);
    ino=vol->find(DNSFILE);
    if(ino && vol->size(ino)==n && vol->read(ino,0,conf,n)==n && !memcmp(conf,line,n))return 1;
    return os->save(DNSFILE,line,n,0)!=0;
}

#endif
static u8 readDNS(void)
{
    u16 ino=vol->find(DNSFILE),n;
    char *p=conf,*end,*next;
    if(!ino)return 0;
    n=vol->read(ino,0,conf,511);
    if(n>511)return 0;
    conf[n]=0;
    for(;p;p=next){
        next=strchr(p,'\n');
        if(next)*next++=0;
        while(*p==' '||*p==9)p++;
        if(strncmp(p,"nameserver",10)||(p[10]!=' '&&p[10]!=9))continue;
        p+=10;
        while(*p==' '||*p==9)p++;
        end=p;
        while(*end && !strchr(" \t\r#;",*end))end++;
        *end=0;
        if(parse(p,resolver))return 1;
    }
    return 0;
}

static u8 sendUDP(u16 n)
{
    u16 sum;
    header(17,n+8);
    put(payload,local);put(payload+2,remote);put(payload+4,n+8);
    put(payload+6,0);
    sum=transport(n+8);
    put(payload+6,sum?sum:65535);
    return sendFrame(n+42);
}

#ifdef LEASE_CLIENT
#include "lease.inc"
#else
/* Preserve the wire question across receive operations. */
static u8 question[164];
static u16 makeQuestion(char *name)
{
    u16 pos=1,label=0;
    while(*name){
        if(pos>=sizeof question-5)return 0;
        if(*name=='.'){
            if(pos==label+1)return 0;
            question[label]=pos-label-1;
            label=pos++;
        }else{
            if(pos-label>63)return 0;
            question[pos++]=*name;
        }
        name++;
    }
    question[label]=pos-label-1;
    if(question[label])question[pos++]=0;
    put(question+pos,1);put(question+pos+2,1);
    return pos+4;
}

/* Compare compressed owner names, bounding pointer chains and packet reads. */
static u16 unpackName(u16 p,u16 n,u8 *out)
{
    u16 end=0,len=0;
    u8 c,hops=0;
    while(p<n){
        c=body[p++];
        if(!c){out[len]=0;return end?end:p;}
        if((c&192)==192){
            if(p>=n||++hops>12)return 0;
            if(!end)end=p+1;
            p=((u16)(c&63)<<8)|body[p];
        }else{
            if(c>63||p+c>n||len+c>=255)return 0;
            out[len++]=c;
            memcpy(out+len,body+p,c);
            len+=c;p+=c;
        }
    }
    return 0;
}
static u8 expected[256],owner[256];
static u8 dnsReply(u16 q)
{
    u16 n=iplen-8,p=12+q,count,len,type;
    if(n<p||word(body)!=transaction||(word(body+2)&0xfa0f)!=0x8000||
       word(body+4)!=1||memcmp(body+12,question,q))return 0;
    memcpy(expected,question,q-4);
    count=word(body+6);
    while(count--){
        p=unpackName(p,n,owner);
        if(!p||p+10>n)return 0;
        type=word(body+p);len=word(body+p+8);p+=10;
        if(len>n-p)return 0;
        if(word(body+p-8)==1&&!strcmp((char*)expected,(char*)owner)){
            if(type==1&&len==4){
                memcpy(answer,body+p,4);
                return answer[0]&&answer[0]<224;
            }
            if(type==5&&unpackName(p,n,expected)!=p+len)return 0;
        }
        p+=len;
    }
    return 0;
}
static u8 lookup(char *name)
{
    u16 q=makeQuestion(name);
    u8 i;
    if(!q||!readDNS())return 0;
    memcpy(host,resolver,4);
    if(!selectHop())return 0;
    for(i=0;i<3;i++)if(arpRequest()&&awaitPacket(0))break;
    if(i==3)return 0;
    local=49152u+(++sequence&8191);remote=53;
    transaction=++sequence;
    for(i=0;i<3;i++){
        memset(body,0,12);
        put(body,transaction);put(body+2,256);put(body+4,1);
        memcpy(body+12,question,q);
        if(sendUDP(q+12)&&awaitPacket(17)&&dnsReply(q))return 1;
    }
    return 0;
}
#ifdef ICMP_TOOLS
#include "echo4.inc"
#else
int program(int argc,char **argv)
{
    int i;
    char *cmd;
    if(argc<2||!*os->cs||!init())return 1;
    cmd=argv[1];

    if(EQ(cmd,"dns")){
        if(argc==3){
            if(os->ids[*os->suDepth].uid)return problem("root only");
            if(!parse(argv[2],resolver)||!writeDNS())return problem("bad DNS address");
        }else if(argc!=2||!readDNS())return problem("no DNS server");
        outs("DNS ");puts80(formatIP(resolver));return 0;
    }
    if(EQ(cmd,"ftpaddr")){
        int hostIndex=2;
        while(hostIndex<argc&&argv[hostIndex][0]=='-'){
            if(EQ(argv[hostIndex],"--port")||EQ(argv[hostIndex],"--user")||EQ(argv[hostIndex],"--password"))hostIndex++;
            hostIndex++;
        }
        if(hostIndex>=argc||!lookup(argv[hostIndex]))return problem("DNS lookup failed");
        argv[hostIndex]=formatIP(answer);
        line[0]=0;
        for(i=2;i<argc;i++){
            if(strlen(line)+strlen(argv[i])+2>sizeof line)return 2;
            if(i>2)strcat(line," ");
            strcat(line,argv[i]);
        }
        strcpy(os->consoleLine,line);os->arguments=os->consoleLine;
        os->command="/lib/csftp";metrics->refresh=7;
        return 0;
    }
    if(argc<3||!lookup(argv[2]))return problem("DNS lookup failed");
    if(EQ(cmd,"nslookup")){
        outs("A ");puts80(formatIP(answer));return 0;
    }
    if(EQ(cmd,"webaddr")){
        line[0]=0;os->command="/lib/csweb";
    }else if(EQ(cmd,"getaddr")){
        line[0]=0;os->command="/bin/csget";
    }else{
        if(strlen(cmd)>8)return 2;
        strcpy(line,cmd);strcat(line," ");os->command=EQ(cmd,"telnet")?"/lib/sessions":"/bin/csdiag";
    }
    strcat(line,formatIP(answer));
    for(i=3;i<argc;i++){
        if(strlen(line)+strlen(argv[i])+2>sizeof line)return 2;
        strcat(line," ");strcat(line,argv[i]);
    }
    strcpy(os->consoleLine,line);os->arguments=os->consoleLine;
    metrics->refresh=7;
    return 0;
}

#endif

#endif
