/* One entry point for ifconfig, dhcp and the boot script. Configuration
 * is parsed as data. Never execute commands from rc.conf. */
#include "lib.h"
#include <string.h>
#define EQ(a,b) (!strcmp((a),(b)))
#define WS(c) ((c)==' ' || (c)=='\t' || (c)=='\r')
#define CONFIG "/etc/rc.conf"
static char config[2049], *specific, *fallback, *router, *dns;
static char *device, *model;
static u8 slotno, wiz, address[4], mask4[4]={255,255,255,0}, gateway[4], server[4];
static char dnsline[36];

static int error(char *why)
{
    outs(device); outs(": "); puts80(why);
    return 1;
}

static char *skip(char *p)
{
    while (WS(*p)) ++p;
    return p;
}

static char *word(char **cursor)
{
    char *start=skip(*cursor), *p=start;
    while (*p && !WS(*p)) ++p;
    if (*p) *p++=0;
    *cursor=p;
    return start;
}

/* Return the value only after checking the closing quote and comment. */
static char *value(char *s)
{
    char *p=skip(s), *end;
    char quote=*p;
    if (quote=='"' || quote==39) {
        end=strchr(++p,quote);
        if (!end) return 0;
        *end++=0;
        end=skip(end);
        if (*end && *end!='#') return 0;
    } else {
        end=strchr(p,'#');
        if (end) *end=0;
    }
    end=p+strlen(p);
    while (end>p && WS(end[-1])) *--end=0;
    return skip(p);
}

static int read_config(void)
{
    u16 ino=vol->find(CONFIG), n;
    char *line=config, *next, *end, *eq, *key;
    char **dest;
    char active[16];
    strcpy(active,"ifconfig_"); strcat(active,device);
    if (!ino) return 0;
    if (vol->size(ino)>=sizeof(config)) return error("rc.conf exceeds 2048 bytes");
    n=vol->read(ino,0,config,sizeof(config)-1);
    if (n!=vol->size(ino)) return error("cannot read " CONFIG);
    config[n]=0;
    for (;line;line=next) {
        next=strchr(line,'\n');
        if (next) *next++=0;
        key=skip(line);
        if (!*key || *key=='#') continue;
        eq=strchr(key,'=');
        if (!eq) continue;
        end=eq;
        while (end>key && WS(end[-1])) --end;
        *end=0;
        if (EQ(key,active)) dest=&specific;
        else if (EQ(key,"ifconfig_default")) dest=&fallback;
        else if (EQ(key,"defaultrouter")) dest=&router;
        else if (EQ(key,"nameserver")) dest=&dns;
        else continue;
        *dest=value(eq+1);
        if (!*dest) return error("bad quoting in " CONFIG);
    }
    return 0;
}

static u8 ipv4(char *p,u8 *dst)
{
    u8 i;
    u16 n;
    for (i=0;i<4;i++) {
        if (*p<'0'||*p>'9') return 0;
        n=0;
        while (*p>='0' && *p<='9') {
            n=n*10+(*p++-'0');
            if (n>255) return 0;
        }
        dst[i]=n;
        if (i<3 && *p++!='.') return 0;
    }
    return !*p;
}

static u8 prefix(char *s)
{
    u16 n=0;
    u8 i;
    if (!*s) return 0;
    while (*s) {
        if (*s<'0'||*s>'9'||(n=n*10+(*s++-'0'))>32) return 0;
    }
    if (!n) return 0;
    memset(mask4,0,4);
    for (i=0;i<n;i++) mask4[i/8]|=128>>(i%8);
    return 1;
}

static u8 valid_mask(void)
{
    u8 i,bit,zero=0;
    for (i=0;i<4;i++) for (bit=128;bit;bit>>=1) {
        if (!(mask4[i]&bit)) zero=1;
        else if (zero) return 0;
    }
    return mask4[0]!=0;
}

static void dotted(u8 *p)
{
    u8 i;
    for (i=0;i<4;i++) {
        if (i) putchar('.');
        dec80(p[i],1);
    }
}

static void show(void)
{
    /* The resident driver keeps IP, gateway and mask in three adjacent
     * four-byte fields. The image builder checks this layout. */
    u8 *ip=os->ip4;
    outs(device);putchar(' ');outs(model);outs(" slot ");dec80(slotno,1);
    if (!ip[0]) { puts80(" unconfigured");return; }
    outs(" inet ");dotted(ip);
    outs(" netmask ");
    dotted(ip+8);outs(" gateway ");dotted(ip+4);
    putchar(10);
}

/* Disable auto-increment while using indexed C accesses: a dummy read
 * of DATA on the 65C02 must not advance the W5100 address register. */
static u8 set_wiz(void)
{
    volatile u8 *io=(volatile u8 *)(0xc084+16u*slotno);
    u8 i,old[18],desired[18],ok=1;
    if (*os->monitor->serial==3) return 0;
    memcpy(desired,gateway,4);
    memcpy(desired+4,mask4,4);
    memcpy(desired+8,os->ether,6);
    memcpy(desired+14,address,4);
    io[0]=1;
    if ((io[0]&3)!=1) return 0;
    io[1]=0;
    for (i=0;i<18;i++) { io[2]=i+1; old[i]=io[3]; }
    for (i=0;i<18;i++) {
        io[2]=i+1;
        io[3]=desired[i];
        if (io[3]!=desired[i]) { ok=0;break; }
    }
    if (!ok) {
        for (i=0;i<18;i++) { io[2]=i+1; io[3]=old[i]; }
    }
    io[0]=3;
    return ok;
}

static int apply(char *spec)
{
    char *p=spec, *a=word(&p), *m, *slash;
    u8 i;
    if (EQ(a,"inet")) a=word(&p);
    slash=strchr(a,'/');
    if (slash) {
        *slash++=0;
        if (!prefix(slash)) return error("invalid prefix length");
    }
    if (!ipv4(a,address)||!address[0]||address[0]>=224) return error("invalid IPv4 address");
    m=word(&p);
    if (*m) {
        if (EQ(m,"netmask")) m=word(&p);
        if (slash||!ipv4(m,mask4)||!valid_mask()) return error("invalid netmask");
        m=word(&p);
        if (*m) router=m;
        if (*skip(p)) return error("unexpected ifconfig argument");
    }
    if (router && *router && !EQ(router,"NO") && !ipv4(router,gateway))
        return error("invalid defaultrouter");
    if (dns && *dns && !EQ(dns,"NO") && (strlen(dns)>15||!ipv4(dns,server)||!server[0]))
        return error("invalid nameserver");
    if (wiz && !set_wiz()) return error("W5100 register check failed or console in use");
    REG(0x68da)=0; /* Static configuration cancels the lease timer. */
    memcpy(os->ip4+4,gateway,4);
    memcpy(os->ip4+8,mask4,4);
    memcpy(os->ip4,address,4);
    if (server[0]) {
        strcpy(dnsline,"nameserver ");strcat(dnsline,dns);strcat(dnsline,"\n");
        i=strlen(dnsline);
        if (!os->save("/etc/resolv.conf",dnsline,i,0)) return error("cannot save DNS");
    }
    show();
    return 0;
}

#include "netinfo.inc"
int program(int argc,char **argv)
{
    char *name=strrchr(argv[0],'/'),*spec;
    int i=1;
    name=name?name+1:argv[0];
    wiz=*os->monitor->slot;
    slotno=wiz?wiz:*os->cs;
    device=wiz?"ue0":REG(0x68df)?"lg0":"cs0";
    model=wiz?"W5100":REG(0x68df)?"LANceGS":"CS8900A";
    if (!slotno) {
        if (EQ(name,"dhcp") && argc==2 && EQ(argv[1],"-r")) return 0;
        puts80("no Ethernet card");return 1;
    }
    if(EQ(name,"route"))return routeCmd(argc,argv);
    if(EQ(name,"netstat"))return sockets(argc,argv);
    if (EQ(name,"ifconfig")) {
        if (argc>1 && EQ(argv[1],device)) ++i;
        if (i==argc) { show();return 0; }
        if (os->ids[*os->suDepth].uid) return error("root only");
        config[0]=0;
        for (;i<argc;i++) {
            if (strlen(config)+strlen(argv[i])+2>sizeof(config)) return error("arguments too long");
            if (*config) strcat(config," ");
            strcat(config,argv[i]);
        }
        return apply(config);
    }
    if (os->ids[*os->suDepth].uid) return error("root only");
    if (argc==2 && EQ(argv[1],"-r")) {
        if (read_config()) return 1;
        spec=specific?specific:fallback;
        if (!spec || !*spec || EQ(spec,"NO")) return 0;
        if (!EQ(spec,"DHCP")) return apply(spec);
    } else if (argc!=1) return error("usage: dhcp [-r]");

    os->consoleLine[0]=0;
    os->arguments=os->consoleLine;
    {
        strcpy(os->consoleLine,"dhcp");
        if (dns && *dns && !EQ(dns,"NO")) {
            if (strlen(dns)>15 || !ipv4(dns,server) || !server[0])
                return error("invalid nameserver");
            strcat(os->consoleLine," ");
            strcat(os->consoleLine,dns);
        }
        os->command="/lib/d";
    }
    os->monitor->m->refresh=7;
    return 0;
}
