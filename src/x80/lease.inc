/* The on-disk timing record is only valid for an armed timer in this boot.
 * The resident timer is outside the saved compiler registers and NIC tags. */
#define RECORD "/etc/dhlease"
#define armed REG(0x68da)
#define deadline (*(volatile u16*)0x68db)
#define clockIRQ (*(volatile u32*)0x3e6)
static struct {
    u32 start,life,t1,t2;
    u8 id[4],fixedDNS[4];
} state;
static u8 wiz,phase,automatic;
static u16 rate;
#include "wizlease.inc"
static u32 nowIRQ(void){
    u32 a;
    do a=clockIRQ;while(a!=clockIRQ);
    return a;
}
static void scheduleLease(u32 delay){
    u32 ticks;
    if(!delay)delay=1;
    if(delay>7200)delay=7200;
    ticks=nowIRQ()+delay*rate;
    deadline=(u16)((ticks+255)>>8);
    strcpy((char*)0x3d7,"/lib/d");
    armed=1;
}
/* Broadcast discover and request. The old configuration is restored
 * before waiting for a reply, so a failed lease does not discard it. */
static u8 sendLease(u8 type)
{
    u8 old[4],ok;
    u16 i=240;
    if(phase!=1){memset(peer,255,6);memset(host,255,4);}
    memset(body,0,300);
    body[0]=1;body[1]=1;body[2]=6;
    put(body+4,0x6502);put(body+6,transaction);
    if(phase)memcpy(body+12,ipaddr,4);
    else body[10]=128;
    memcpy(body+28,macaddr,6);
    put(body+236,0x6382);put(body+238,0x5363);
    body[i++]=53;body[i++]=1;body[i++]=type;
    if(type==3&&!phase){
        body[i++]=50;body[i++]=4;memcpy(body+i,offer,4);i+=4;
        body[i++]=54;body[i++]=4;memcpy(body+i,server,4);i+=4;
    }
    body[i++]=55;body[i++]=6;body[i++]=1;body[i++]=3;
    body[i++]=6;body[i++]=51;body[i++]=58;body[i++]=59;body[i]=255;
    if(wiz)return sendW();
    if(phase)return sendUDP(300);
    memcpy(old,ipaddr,4);memset(ipaddr,0,4);
    ok=sendUDP(300);
    memcpy(ipaddr,old,4);
    return ok;
}

/* Return 1 for the expected response, 2 for a matching NAK. */
static u8 leaseReply(u8 expected)
{
    u16 len,i=240,n;
    u8 *id=0,*maskOpt=0,*gwOpt=0,*dnsOpt=0;
    u8 type=0,opt,size;
    u32 lifetime=0,t1=0,t2=0;
    if(wiz){
        n=receiveW();
        if(n<240)return 0;
    }else{
    len=receive();
    if(len<282||word(frame+12)!=0x800||frame[14]!=0x45||frame[23]!=17||
       (word(frame+20)&0x3fff)||checksum(iphdr,20,0))return 0;
    n=word(payload+4);
    if(n<248||n>len-34||word(frame+16)!=n+20||word(payload)!=67||
       word(payload+2)!=68||(word(payload+6)&&transport(n)))return 0;
    n-=8;
    }
    if(body[0]!=2||body[1]!=1||body[2]!=6||word(body+4)!=0x6502||
       word(body+6)!=transaction||memcmp(body+28,macaddr,6)||
       word(body+236)!=0x6382||word(body+238)!=0x5363)return 0;
    while(i<n){
        opt=body[i++];
        if(opt==255)break;
        if(!opt)continue;
        if(i==n)return 0;
        size=body[i++];
        if(size>n-i)return 0;
        if(opt==53 && size==1)type=body[i];
        if(opt==54 && size==4)id=body+i;
        if(opt==1 && size==4)maskOpt=body+i;
        if(opt==3 && size>=4)gwOpt=body+i;
        if(opt==6 && size>=4)dnsOpt=body+i;
        if(size==4){
            if(opt==51)lifetime=longword(body+i);
            if(opt==58)t1=longword(body+i);
            if(opt==59)t2=longword(body+i);
        }
        i+=size;
    }
    if(!id||!id[0]||(expected==5 && phase!=2 && memcmp(id,server,4)))return 0;
    if(expected==5 && type==6)return 2;
    if(type!=expected||!body[16]||body[16]>=224)return 0;
    if(expected==2){
        memcpy(offer,body+16,4);
        memcpy(server,id,4);
    }else if(memcmp(offer,body+16,4))return 0;
    if(expected==5){
        if(!lifetime)return 0;
        state.life=lifetime;
        state.t1=t1?t1:lifetime/2;
        state.t2=t2?t2:lifetime-lifetime/8-(lifetime%8!=0);
        if(state.t1>=state.t2||state.t2>=lifetime){
            state.t1=lifetime/2;state.t2=lifetime-(lifetime/8)-(lifetime%8!=0);
        }
        memcpy(server,id,4);
    }
    if(maskOpt)memcpy(netmask,maskOpt,4);
    if(gwOpt)memcpy(router,gwOpt,4);
    if(dnsOpt)memcpy(resolver,dnsOpt,4);
    return 1;
}

static u8 exchangeLease(u8 type)
{
    u8 attempt,status;
    u16 count;
    for(attempt=0;attempt<(automatic?1:3);attempt++){
        if(!sendLease(type))return 0;
        for(count=0;count<4500;count++){
            /* DHCP message types are not consecutive. Type 4 is DECLINE. */
            status=leaseReply(type==1 ? 2 : 5);
            if(status)return status;
            if(!automatic&&REG(0xc000)==0x83){REG(0xc010)=0;return 0;}
        }
    }
    return 0;
}


static u8 validMask(void){
    u8 i,bit,zero=0;
    if(!netmask[0])return 0;
    for(i=0;i<4;i++)for(bit=128;bit;bit>>=1){
        if(!(netmask[i]&bit))zero=1;
        else if(zero)return 0;
    }
    return 1;
}
static void invalidate(void){
    memset(ipaddr,0,12);
    if(wiz)addressW(ipaddr);
    armed=0;
}
static int acquire(void){
    u8 status=0;
    u32 age=0,limit;
    u16 ino;
    local=68;remote=67;
    transaction=++sequence^(u16)metrics->launches;
    if(automatic&&ipaddr[0]){
        ino=vol->find(RECORD);
        if(!ino||vol->read(ino,0,&state,sizeof state)!=sizeof state)return 1;
        age=(nowIRQ()-state.start)/rate;
        if(age<state.t1){scheduleLease(state.t1-age);return 0;}
        if(age>=state.life)invalidate();
        else{
            phase=age>=state.t2?2:1;
            memcpy(offer,ipaddr,4);memcpy(server,state.id,4);
            memcpy(netmask,maskip,4);memcpy(router,gateway,4);
            if(phase==1){
                memcpy(host,server,4);
                if(!wiz&&(!selectHop()||!arpRequest()||!awaitPacket(0)))goto retry;
            }
        }
    }
    if(!phase){
        if(wiz){memset(offer,0,4);addressW(offer);}
        if(exchangeLease(1)!=1)goto retry;
    }
    status=exchangeLease(3);
    if(status==2){
        invalidate();scheduleLease(2);return 1;
    }
    if(status!=1||!validMask())goto retry;
    if(state.fixedDNS[0])memcpy(resolver,state.fixedDNS,4);
    if(resolver[0]&&!writeDNS())goto retry;
    state.start=nowIRQ();
    memcpy(state.id,server,4);
    if(state.life!=0xffffffffUL&&!os->save(RECORD,(char*)&state,sizeof state,0))goto retry;
    memcpy(ipaddr,offer,4);memcpy(maskip,netmask,4);memcpy(gateway,router,4);
    if(state.life==0xffffffffUL)armed=0;
    else scheduleLease(state.t1);
    if(!automatic){
        outs(wiz?"ue0 ":lance?"lg0 ":"cs0 ");outs("DHCP BOUND ");puts80(formatIP(ipaddr));
    }
    return 0;
retry:
    if(automatic){
        if(phase){
            age=(nowIRQ()-state.start)/rate;
            if(age>=state.life)invalidate();
            else{
                limit=age<state.t2?state.t2:state.life;
                scheduleLease((limit-age)/2);
                return 1;
            }
        }
        scheduleLease(10);
    }else puts80("DHCP failed");
    return 1;
}
int program(int argc,char **argv){
    int result;
    u8 kind=REG(0x2ed);
    rate=kind==4?REG(0x2fc):kind==2?128:kind==3?64:1024;
    if(!rate)return 1;
    automatic=argc==1;
    if(automatic){
        if(!armed||(int)((u16)(nowIRQ()>>8)-deadline)<0)return 1;
        scheduleLease(5);
        /* Init redraws the prompt after loading the editor overlay. */
        if(REG(0x3c0))*os->cursor-=*os->cursor%80;
    }else{
        if(os->ids[*os->suDepth].uid||!EQ(argv[1],"dhcp"))return 1;
        if(argc>2&&!parse(argv[2],state.fixedDNS))return 1;
    }
    wiz=*os->monitor->slot;
    if(wiz){
        if(*os->monitor->serial==3)return 1;
        if(!openW()){wizport[0]=3;return 1;}
    }else if(!*os->cs||!init())return 1;
    result=acquire();
    if(wiz){commandW(16);addressW(ipaddr);wizport[0]=3;}
    return result;
}
