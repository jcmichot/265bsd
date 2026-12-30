#pragma code-name ("NET")
#pragma rodata-name ("NETR")
/* Uthernet II, bus indirect du W5100. Une socket bloquante, IPv4 statique. */
#include "sys.h"
#include "monitor.h"
#include <string.h>
/* Accès absolus, relogés en RAM par bindslot() avant toute requête. */
extern void __fastcall__ bindslot(u8 slot);
extern void __fastcall__ setmode(u8 v);
extern void __fastcall__ sethigh(u8 v);
extern void __fastcall__ setlow(u8 v);
extern void __fastcall__ datawrite(u8 v);
extern u8 mode(void),high(void),low(void),dataread(void);
u8 slot,csSlot;
#define CR 0x401
#define IR 0x402
#define SR 0x403
#define TX_FREE 0x420
#define TX_WR 0x424
#define RX_SIZE 0x426
#define RX_RD 0x428
#define MASK 2047
#define LIMIT 12000u
/* Modifier avant utilisation, ou lancer IFCONFIG avant chaque session. */
u8 ip[4]={192,168,1,65}, gw[4]={192,168,1,1}, mask[4]={255,255,255,0};
u8 mac[6]={2,0x65,0x02,0,0,0x65};
u16 source=49152u;
#pragma code-name ("CODE")
static void address(u16 a) {
    sethigh(a>>8);
    setlow(a);
}
u8 rd(u16 a) { if(a>=0x6000&&a<0x8000)counters.netRx++;address(a); return dataread(); }
#pragma code-name ("NETLIB")
void wr(u16 a,u8 v) { if(a>=0x4000&&a<0x6000)counters.netTx++;address(a); datawrite(v); }
void block(u16 a,const u8 *p,u8 n) {
    address(a);
    while(n--) datawrite(*p++);
}
u16 word(u16 a) {
    u16 v;
    v=rd(a);
    return (v<<8)|rd(a+1);
}
void putword(u16 a,u16 v) {
    address(a);
    datawrite(v>>8);
    datawrite(v);
}
/* Les compteurs sur 16 bits peuvent changer entre deux lectures. */
u16 stable(u16 a) {
    u8 n=8;
    u16 v;
    do {
        v=word(a);
        if(v==word(a)) return v;
    } while(--n);
    return 0;
}
static u8 command(u8 op) {
    u16 n=LIMIT;
    wr(CR,op);
    while(--n) if(!rd(CR)) return 1;
    return 0;
}
#pragma code-name ("PROBE")
#pragma rodata-name ("PROBER")
/* Écarter les ROM de stockage et les entrées firmware connues.
 * Le slot 3 du IIe est normalement masqué par la ROM 80 colonnes. */
static u8 reservedSlot(u8 candidate) {
    u16 rom=0xc000u+((u16)candidate<<8);
    u8 masked,skip;
    if(candidate==REG(0xe06f) || candidate==MOUSE_SLOT || candidate==serialSlot || candidate==clockSlot ||
       ((serialROM|clockROM|diskROM|fdMask|VIA_FIRST|VIA_PAIR)&(1u<<candidate)))return 1;
    if(candidate==(REG(0x0883)>>4)) return 1;
#if TIMER==1
    if(candidate==4) return 1;
#endif
    masked=(candidate==3 && !(REG(0xc017)&128));
    if(masked) REG(0xc00b)=0;
    skip=(REG(rom+1)==0x20 && REG(rom+3)==0 && REG(rom+5)==3)
       || (REG(rom+5)==0x38 && REG(rom+7)==0x18 && REG(rom+11)==1);
    if(masked) REG(0xc00a)=0;
    /* Libérer la ROM d'extension après consultation du slot. */
    (void)REG(0xcfff);
    return skip;
}

/* Deux lectures du port de données doivent faire évoluer l'adresse.
 * Seuls MR et le pointeur changent sur un W5100, puis sont restaurés. */
static u8 identify(u8 candidate) {
    u8 old,hi,lo,found;
    if(reservedSlot(candidate)) return 0;
    wizTest|=1u<<candidate;
    bindslot(candidate);
    old=mode();
    if(old&0xe4) return 0;
    setmode(3);
    if(mode()!=3) return 0;
    hi=high(); lo=low();
    address(0x0402);
    found=(high()==4 && low()==2);
    if(found) {
        dataread();
        found=(high()==4 && low()==3);
        dataread();
        found=found && high()==4 && low()==4;
    }
    sethigh(hi); setlow(lo); setmode(old);
    return found;
}

/* Lecture du numéro EISA et du type Crystal, sans réinitialisation. */
static u8 crystal(u8 s){
    volatile u8 *io=(volatile u8 *)(0xc080+16u*s);
    u8 lo,hi,ok;
    if(reservedSlot(s))return 0;
    csTest|=1u<<s;
    lo=io[10];hi=io[11];
    io[10]=0;io[11]=0;
    ok=io[12]==14&&io[13]==99;
    if(ok){
        io[10]=2;
        ok=io[12]==0&&!(io[13]&0xe0);
    }
    io[10]=lo;io[11]=hi;
    return ok;
}
void detect(void) {
    static const char csName[]="CS8900A SLOT ",present[]="UTHERNET II SLOT ",absent[]="W5100 ABSENT\n";
    static const u8 order[]={3,5,4,2,1,7,6};
    u8 i;
    counters.logFlags|=16;
    wizTest=csTest=0;
    slot=0;
    for(i=0;i<sizeof(order);i++) {
        if(!(SCANMASK & (1u<<order[i]))) continue;
        if(identify(order[i])) { slot=order[i]; break; }
    }
    csSlot=0;
    if(!slot)for(i=0;i<sizeof(order);i++){
        if((SCANMASK&(1u<<order[i]))&&crystal(order[i])){
            csSlot=order[i];
            if(counters.refresh==11)return;
            text(csName);number(csSlot);emit(10);
            return;
        }
    }

    if(counters.refresh==11)return;
    if(slot) { text(present); number(slot); emit(10); }
    else text(absent);
}

#pragma rodata-name ("NETR")
#pragma code-name ("NETLIB")
u8 init(void) {
    u16 n=LIMIT;
    if(!slot) return 0;
    if(serial==3)return 1; /* Preserve the live console socket. */
    setmode(0x80);
    while(mode()&0x80) if(!--n) return 0;
    setmode(3); /* IND et AI */
    if((mode()&3)!=3) return 0;
    block(1,gw,4);
    block(5,mask,4);
    block(9,mac,6);
    block(15,ip,4);
    wr(0x1a,0x55);
    wr(0x1b,0x55);
    for(n=0;n<6;n++) if(rd(9+n)!=mac[n]) return 0;
    return 1;
}
void dotted(const u8 *v) {
    u8 i;
    for(i=0;i<4;i++) {
        if(i) emit('.');
        number(v[i]);
    }
}
#pragma code-name ("NET")
void netinfo(void) {
    if(slot) { text("W5100 SLOT "); number(slot); }
    else text("W5100 ABSENT");
    text(" IP "); dotted(ip);
    text(" MASK "); dotted(mask);
    text(" GW "); dotted(gw); emit(10);
}
#pragma code-name ("NETLIB")
char *cursor;
u8 decimal(u16 max,u16 *v) {
    u8 digit;
    *v=0;
    if(*cursor<'0'||*cursor>'9') return 0;
    while(*cursor>='0'&&*cursor<='9') {
        digit=*cursor++-'0';
        if(*v>(max-digit)/10) return 0;
        *v=*v*10+digit;
    }
    return 1;
}
u8 parseip(u8 *out) {
    u8 i;
    u16 v;
    for(i=0;i<4;i++) {
        if(!decimal(255,&v)) return 0;
        out[i]=v;
        if(i<3 && *cursor++!='.') return 0;
    }
    return 1;
}
#pragma code-name ("NET")
static u8 sendline(const char *msg) {
    u16 p,n;
    u8 flags;
    n=LIMIT;
    while(stable(TX_FREE)<strlen(msg)+2) if(!--n) return 0;
    p=word(TX_WR);
    while(*msg) { wr(0x4000+(p&MASK),*msg++); p++; }
    wr(0x4000+(p&MASK),13); p++;
    wr(0x4000+(p&MASK),10); p++;
    putword(TX_WR,p);
    wr(IR,0x18);
    if(!command(0x20)) return 0;
    n=LIMIT;
    while(--n) {
        flags=rd(IR);
        if(flags&8) return 0;
        if(flags&16) return 1;
    }
    return 0;
}
static u8 receive(u8 udp) {
    u16 count,p,n=LIMIT,len;
    u8 c;
    do {
        count=stable(RX_SIZE);
        if(!count && !udp && (rd(SR)==0x1c || !rd(SR))) return 0;
        if(!--n || (rd(IR)&8)) return 0;
    } while(!count);
    if(count>2048) return 0;
    p=word(RX_RD);
    if(udp) {
        if(count<8) return 0;
        len=rd(0x6000+((p+6)&MASK));
        len=(len<<8)|rd(0x6000+((p+7)&MASK));
        if(len>count-8) return 0;
        p+=8;
        count=len;
    }
    while(count--) {
        c=rd(0x6000+(p&MASK));
        p++;
        if(c==10 || (c>=32 && c<127)) emit(c);
        /* Une réponse TCP peut être fragmentée entre plusieurs lectures. */
        if(!udp && c==10) break;
    }
    putword(RX_RD,p);
    if(!command(0x40)) return 0;
    return udp || c==10 ? 1 : 2;
}
void netcmd(char *cmd,char *args) {
    u8 dest[4],m[4],g[4],udp,server,state,chunks;
    u16 port,n;
    cursor=args;
    if(!strcmp(cmd,"ifconfig")) {
        if(*args) {
            if(EUID){failed=1;text("ROOT ONLY\n");return;}
            if(!parseip(dest)||*cursor++!=' '||!parseip(m)||
               *cursor++!=' '||!parseip(g)||*cursor) goto syntax;
            if(serial==3){text("CONSOLE IN USE\n");return;}
            memcpy(ip,dest,4); memcpy(mask,m,4); memcpy(gw,g,4);
            if(slot&&!init()){text("W5100 INIT FAILED\n");return;}
        }
        netinfo();
        return;
    }
    udp=!strcmp(cmd,"udp");
    server=!strcmp(cmd,"listen");
    if(!server && (!parseip(dest)||*cursor++!=' ')) goto syntax;
    if(!decimal(65535u,&port)||
       !port||*cursor++!=' '||!*cursor) goto syntax;
    text("U2 REQUEST\n"); flush();
    if(!slot || !init()) { text("W5100 ABSENT\n"); return; }
    wr(0x400,udp?2:1);
    putword(0x404,server?port:source++);
    if(!source) source=49152u;
    if(!command(1)||rd(SR)!=(udp?0x22:0x13)) goto fail;
    if(server) {
        if(!command(2)) goto fail;
        text("LISTENING ON "); number(port); emit(10); flush();
    } else {
        block(0x40c,dest,4);
        putword(0x410,port);
        if(!udp && !command(4)) goto fail;
    }
    if(!udp) {
        n=LIMIT;
        while(rd(SR)!=0x17) if(!--n || (rd(IR)&8)) goto fail;
    }
    if(!server && !sendline(cursor)) goto fail;
    chunks=32;
    do {
        state=receive(udp);
        if(!state || !--chunks) goto fail;
    } while(state==2);
    if(server && !sendline(cursor)) goto fail;
    if(!udp) command(8);
    command(0x10);
    emit(10);
    return;
fail:
    command(0x10);
    text("NETWORK ERROR\n");
    return;
syntax:
    text("BAD ADDRESS OR ARGUMENTS\n");
}

/* Le lieur de l'image place le point d'entrée de la commande et son
 * nom dans le descripteur à $8500. Les protocoles sont sur disque. */
#include "x80/abi.h"
#pragma code-name ("NETSTART")
typedef void (*NetworkCommand)(char*,char*);
u8 netStart(Xapi *api){
    char *arg=api->arguments;
    char *cmd=(char*)0x8502;
    if(*cmd=='n' && cmd[1]=='f' && *arg=='@'){
        cmd=++arg;
        while(*arg&&*arg!=' ')arg++;
        if(*arg)*arg++=0;
    }
    (*(NetworkCommand*)0x8500)(cmd,arg);
    return failed;
}
