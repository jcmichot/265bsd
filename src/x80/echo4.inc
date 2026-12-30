#ifdef PING_LOOP
#include "pingloop.inc"
#else
/* The ICMP probe sequence is local to this invocation. The IRQ counter
 * is sampled twice to avoid torn reads on the 8-bit bus. */
static u16 hz,ident,serialNo,sent,got;
static u32 totalTicks,squares,shortest,longest;
static u8 stopped;
static u32 clockNow(void){
    u32 a;
    do a=*(volatile u32*)0x3e6;while(a!=*(volatile u32*)0x3e6);
    return a;
}
static u8 cancel(void){
    if(REG(0xc000)==0x83){REG(0xc010)=0;stopped=1;}
    return stopped;
}
static void fixed(u32 n){
    dec80(n/1000,1);putchar('.');
    n%=1000;
    if(n<100)putchar('0');
    if(n<10)putchar('0');
    dec80(n,1);
}
static u16 root32(u32 n){
    u32 bit=1UL<<30,x=0;
    while(bit){
        if(n>=x+bit){n-=x+bit;x=(x>>1)+bit;}
        else x>>=1;
        bit>>=2;
    }
    return x;
}
static void macText(u8 *mac){
    u8 i;
    char *digits="0123456789abcdef";
    for(i=0;i<6;i++){
        if(i)putchar(':');
        putchar(digits[mac[i]>>4]);putchar(digits[mac[i]&15]);
    }
}
static u8 resolvePeer(void){
    u8 i;
    for(i=0;i<3;i++)if(arpRequest()&&awaitPacket(0))return 1;
    return 0;
}
static int arpInfo(char *arg){
    u8 ok=1;
    if(!arg||EQ(arg,"-a")){
        outs(formatIP(ipaddr));outs(" at ");macText(macaddr);puts80(" local");
        if(!gateway[0])return 0;
        memcpy(host,gateway,4);
    }else if(!parse(arg,host))return problem("numeric ARP address required");
    if(!onLink(host))return problem("ARP requires an on-link peer");
    nextHop=host;
    outs(formatIP(host));outs(" at ");
    if(resolvePeer())macText(peer);
    else{outs("(incomplete)");ok=0;}
    puts80(*os->monitor->slot?" on ue0":lance?" on lg0":" on cs0");
    return !ok;
}
/* Only accept a matching echo or an ICMP error quoting this exact probe. */
static u8 response(void){
    u16 n=receive(),len;
    u8 *q=payload+8;
    if(n<42||word(frame+12)!=0x800||frame[14]!=0x45||frame[23]!=1||
       (word(frame+20)&0x3fff)||memcmp(frame+30,ipaddr,4)||checksum(iphdr,20,0))return 0;
    len=word(frame+16);
    if(len<28||len>n-14||checksum(payload,len-20,0))return 0;
    if(!word(payload)&&len==84&&!memcmp(frame+26,host,4)&&
       word(payload+4)==ident&&word(payload+6)==serialNo)return 1;
    if(len>=56&&(payload[0]==11||payload[0]==3)&&q[0]==0x45&&q[9]==1&&
       !memcmp(q+12,ipaddr,4)&&!memcmp(q+16,host,4)&&q[20]==8&&
       word(q+24)==ident&&word(q+26)==serialNo)return payload[0];
    return 0;
}
static u8 probe(u8 ttl,u8 trace){
    u8 r=0,i;
    u32 start,elapsed,us;
    u16 budget=9000;
    local=ident+serialNo;
    header(1,64);frame[22]=ttl;
    put(frame+24,0);put(frame+24,checksum(iphdr,20,0));
    put(payload,0x800);put(payload+2,0);
    put(payload+4,ident);put(payload+6,serialNo);
    for(i=8;i<64;i++)payload[i]=i;
    put(payload+2,checksum(payload,64,0));
    start=clockNow();
    if(!sendFrame(98)){puts80("send failed");stopped=1;return 0;}
    sent++;
    do{
        r=response();elapsed=clockNow()-start;
        if(r||cancel())break;
    }while(elapsed<hz&&--budget);
    if(!r){if(trace)puts80("*");return 0;}
    us=elapsed*1000000UL/hz;

    if(trace)outs(formatIP(frame+26));
    else if(r==1){
        outs("64 bytes from ");outs(formatIP(host));outs(": icmp_seq=");
        dec80(serialNo,1);outs(" ttl=");dec80(frame[22],1);outs(" time");
        if(!got||elapsed<shortest)shortest=elapsed;
        if(elapsed>longest)longest=elapsed;
        totalTicks+=elapsed;squares+=elapsed*elapsed;got++;
    }else return r;
    if(!elapsed){if(trace)putchar(' ');putchar('<');fixed(1000000UL/hz);}
    else{putchar(trace?' ':'=');fixed(us);}
    outs(" ms");
    if(r==3)outs(" !unreachable");
    putchar(10);
    return r;
}
static void stats(char *name){
    u16 loss;
    u32 mean,var;
    outs("--- ");outs(name);puts80(" ping statistics ---");
    dec80(sent,1);outs(" packets transmitted, ");dec80(got,1);outs(" packets received, ");
    loss=sent?(u32)(sent-got)*1000/sent:0;
    dec80(loss/10,1);putchar('.');dec80(loss%10,1);puts80("% packet loss");
    if(got){
        /* Compute population variance in ticks, centering first to keep
         * 255 one-second samples within the 32-bit accumulator. */
        u32 rem=totalTicks%got,scale=1;
        mean=totalTicks/got;
        var=squares-mean*(totalTicks+rem);
        while(var<=42949672UL&&scale<1000){var*=100;scale*=10;}
        rem=rem*scale/got;
        var=var/got-rem*rem;
        outs("round-trip min/avg/max/stddev = ");
        fixed(shortest*1000000UL/hz);putchar('/');
        fixed((mean*1000000UL+(totalTicks%got)*1000000UL/got)/hz);putchar('/');
        fixed(longest*1000000UL/hz);putchar('/');
        fixed((u32)root32(var)*(1000000UL/scale)/hz);
        puts80(" ms");
    }
}
static int runProbe(int ac,char **av){
    char *cmd=strrchr(av[0],'/'),*name,*end;
    u8 trace,r=0,kind=REG(0x2ed);
    u16 count;
    u32 value;
    cmd=cmd?cmd+1:av[0];
    if(EQ(cmd,"arp"))return ac>2?2:arpInfo(ac==2?av[1]:0);
    trace=EQ(cmd,"traceroute");count=trace?30:1;
    if(ac==4&&EQ(av[1],trace?"-m":"-c")){
        value=strtoul(av[2],&end,10);
        if(*end||!value||value>255)return problem("count must be 1..255");
        count=value;
    }else if(ac!=2)return problem(trace?"traceroute [-m hops] host":"ping [-c count] host");
    name=av[ac-1];
    if(!parse(name,host)){
        if(!lookup(name))return problem("DNS lookup failed");
        memcpy(host,answer,4);
    }
    if(!selectHop())return problem("no route");
    outs(trace?"traceroute to ":"PING ");outs(name);outs(" (");outs(formatIP(host));
    if(trace){outs("), ");dec80(count,1);puts80(" hops max");}
    else puts80("): 56 data bytes");
    if(!resolvePeer())return problem("ARP timeout");
    hz=kind==4?REG(0x2fc):kind==2?128:kind==3?64:1024;
    if(!hz||!kind)return problem("periodic IRQ required");
    ident=++sequence^(u16)metrics->launches;
    for(serialNo=0;serialNo<count&&!stopped;serialNo++){
        if(trace){dec80(serialNo+1,2);outs("  ");}
        r=probe(trace?serialNo+1:64,trace);
        if(trace&&(r==1||r==3))break;
    }
    if(!trace)stats(name);
    return trace?r!=1:!got;
}
#endif
int program(int ac,char **av){
    int result;
    if(!ipaddr[0])return problem("interface not configured");
    if(*os->monitor->slot){
        if(!rawOpen())return problem("MACRAW socket 0 busy");
    }else if(!*os->cs||!init())return problem("card unavailable");
    result=runProbe(ac,av);
    if(*os->monitor->slot){commandW(16);wizport[0]=3;}
    return result;
}
