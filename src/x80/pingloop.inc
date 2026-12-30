/* One tick clock for sending, matching late replies and measuring RTT.
 * DNS has finished before the first send. Reuse its scratch space. */
static u32 sentAt[255];
#define received expected
static u16 hz,ident,sent,got;
static u32 totalTicks,squares,shortest,longest;
static u8 stopped,flood;
static u32 interval;
static u16 count=5;

static u8 options(int ac,char **av){
    u8 hasInterval=0;
    u32 seconds=1,part=0,scale=1;
    char *p,*end;
    int i;
    for(i=1;i<ac-1;i++){
        if(EQ(av[i],"-f")){flood=1;continue;}
        if(i+1>=ac-1)return 0;
        if(EQ(av[i],"-c")){
            u32 v=strtoul(av[++i],&end,10);
            if(!v||v>255||*end)return 0;
            count=v;
        }else if(EQ(av[i],"-i")&&!hasInterval){
            hasInterval=1;
            p=av[++i];
            seconds=0;
            if(*p!='.'&&(*p<'0'||*p>'9'))return 0;
            while(*p>='0'&&*p<='9'){
                seconds=seconds*10+(*p++-'0');
                if(seconds>1000000UL)return 0;
            }
            if(*p=='.'){
                p++;
                while(*p>='0'&&*p<='9'){
                    if(scale<1000000UL){part=part*10+(*p-'0');scale*=10;}
                    else if(*p!='0')part|=1;
                    p++;
                }
            }
            if(*p||(!seconds&&!part))return 0;
        }else return 0;
    }
    if(ac<2||av[ac-1][0]=='-'||(flood&&hasInterval))return 0;
    if((!seconds||flood)&&os->ids[*os->suDepth].uid){
        puts80("Root required for -f or intervals below one second");
        return 0;
    }
    interval=seconds*hz+(part*hz+scale-1)/scale;
    return 1;
}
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
static u8 resolvePeer(void){
    u8 i;
    for(i=0;i<3;i++)if(arpRequest()&&awaitPacket(0))return 1;
    return 0;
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
static u8 sendEcho(void){
    u8 i;
    local=ident+sent;
    header(1,64);
    put(payload,0x800);put(payload+2,0);
    put(payload+4,ident);put(payload+6,sent);
    for(i=8;i<64;i++)payload[i]=i;
    put(payload+2,checksum(payload,64,0));
    sentAt[sent]=clockNow();
    if(!sendFrame(98))return 0;
    sent++;
    return 1;
}
static u8 replyEcho(void){
    u16 id;
    u32 elapsed;
    if(receive()<98||word(frame+12)!=0x800||frame[14]!=0x45||
       frame[23]!=1||word(frame+16)!=84||(word(frame+20)&0x3fff)||
       memcmp(frame+30,ipaddr,4)||memcmp(frame+26,host,4)||
       word(payload)||word(payload+4)!=ident||checksum(iphdr,20,0)||
       checksum(payload,64,0))return 0;
    id=word(payload+6);
    if(id>=sent||received[id])return 0;
    elapsed=clockNow()-sentAt[id];
    if(elapsed>hz)return 0;
    received[id]=1;
    if(!got||elapsed<shortest)shortest=elapsed;
    if(elapsed>longest)longest=elapsed;
    totalTicks+=elapsed;squares+=(u32)elapsed*elapsed;got++;
    if(!flood){
        outs("64 bytes from ");outs(formatIP(host));outs(": icmp_seq=");
        dec80(id,1);outs(" ttl=");dec80(frame[22],1);
        outs(elapsed?" time=":" time<");
        fixed((elapsed?elapsed:1)*1000000UL/hz);puts80(" ms");
    }
    return 1;
}
static int runProbe(int ac,char **av){
    u8 kind=REG(0x2ed),ready=1;
    u32 last=0,now;
    u16 deadline;
    char *name=av[ac-1];
    hz=kind==4?REG(0x2fc):kind==2?128:kind==3?64:1024;
    if(!hz||!kind)return problem("periodic IRQ required");
    if(!options(ac,av))return problem("ping [-c count] [-i seconds | -f] host");
    if(!parse(name,host)){
        if(!lookup(name))return problem("DNS lookup failed");
        memcpy(host,answer,4);
    }
    if(!selectHop())return problem("no route");
    outs("PING ");outs(name);outs(" (");outs(formatIP(host));puts80("): 56 data bytes");
    if(!resolvePeer())return problem("ARP timeout");
    ident=++sequence^(u16)metrics->launches;
    memset(received,0,256);
    /* The tick already in progress may end immediately after TX. On the
     * LAN91C96 allow complete ticks before initiating another MMU transfer.
     * An echo reply bypasses this fallback, even in the current tick. */
    deadline=(hz+99)/100+lance;
    /* The deadline is relative to transmission, never to reply display.
     * In flood mode a reply releases the next request immediately. */
    while(!cancel()){
        /* Service queued replies before reusing the shared RX/TX frame.
         * The LAN91C96 can queue more than one reply while we transmit. */
        if(got<sent && replyEcho() && flood){
            ready=1;
            if(lance)while(got<sent && replyEcho()){}
        }
        now=clockNow()-last;
        if(sent==count){
            if(got==sent||now>=hz)break;
            continue;
        }
        if(ready || now>=(flood?deadline:interval)){
            if(!sendEcho()){puts80("send failed");break;}
            /* The 65C02 may spend an entire tick preparing the frame.
             * Poll RX for the full interval after handing it to the NIC. */
            last=flood?clockNow():sentAt[sent-1];
            ready=0;
        }
    }
    stats(name);
    return !got;
}
