#include "routes.inc"
#include "socketview.inc"
static void routes(void){
    u8 i;
    Route4 *r;
    outs("Routing table on ");puts80(device);
    if(os->ip4[4]){outs("default via ");dotted(os->ip4+4);putchar(10);}
    if(os->ip4[0]){
        for(i=0;i<4;i++)address[i]=os->ip4[i]&os->ip4[8+i];
        dotted(address);outs(" netmask ");dotted(os->ip4+8);puts80(" connected");
    }
    if(!readRoutes()){puts80("invalid route file");return;}
    for(i=0;i<table4.used;i++){
        r=&table4.row[i];
        dotted(r->net);putchar('/');dec80(r->bits,1);outs(" via ");dotted(r->via);
        if(!onLink(r->via))outs(" inactive");
        putchar(10);
    }
}
static int routeCmd(int ac,char **av){
    u8 i,bits=32,add;
    char *dst,*slash;
    Route4 *r;
    if(ac==1||(ac==2&&EQ(av[1],"show"))){routes();return 0;}
    if(ac==3&&EQ(av[1],"get")){
        u8 *via;
        if(!ipv4(av[2],address))return error("bad destination");
        via=findRoute(address);
        if(!via)via=onLink(address)?address:os->ip4+4;
        if(!via[0])return error("no route");
        dotted(address);outs(" via ");dotted(via);putchar(' ');puts80(device);return 0;
    }
    if(os->ids[*os->suDepth].uid)return error("root only");
    add=EQ(av[1],"add");
    if(!add&&!EQ(av[1],"delete")&&!EQ(av[1],"del"))goto usage;
    if(ac>2&&(EQ(av[2],"-net")||EQ(av[2],"-host"))){av++;ac--;}
    if(ac!=(add?4:3))goto usage;
    if(add&&(!ipv4(av[3],gateway)||!onLink(gateway)))return error("gateway must be on link");
    dst=av[2];
    if(EQ(dst,"default")||EQ(dst,"0.0.0.0/0")){
        memcpy(address,os->ip4,4);memcpy(mask4,os->ip4+8,4);
        if(wiz&&!set_wiz())return error("gateway update failed");
        memcpy(os->ip4+4,gateway,4);routes();return 0;
    }
    slash=strchr(dst,'/');
    memset(mask4,255,4);
    if(slash){*slash++=0;if(!prefix(slash))goto usage;bits=atoi(slash);}
    if(!ipv4(dst,address))goto usage;
    for(i=0;i<4;i++)address[i]&=mask4[i];
    if(!readRoutes())return error("invalid route file");
    for(i=0;i<table4.used;i++){
        r=&table4.row[i];
        if(r->bits==bits&&!memcmp(r->net,address,4))break;
    }
    if(add){
        if(i==ROUTE_LIMIT)return error("table full");
        if(i==table4.used)table4.used++;
        r=&table4.row[i];r->bits=bits;
        memcpy(r->net,address,4);memcpy(r->via,gateway,4);
    }else{
        if(i==table4.used)return error("not found");
        table4.row[i]=table4.row[--table4.used];
    }
    if(!os->save(ROUTE_FILE,(char*)&table4,sizeof table4,0))return error("cannot save routes");
    routes();return 0;
usage:
    return error("route [show|get IP|add DEST GW|delete DEST]");
}
static u16 reg16(u16 a){
    u16 hi=os->monitor->regread(a);
    return (hi<<8)|os->monitor->regread(a+1);
}
static int sockets(int ac,char **av){
    u8 i,j,s,found=0,listen=0;
    u16 base;
    for(i=1;i<ac;i++){
        if(EQ(av[i],"-rn")||EQ(av[i],"-r")){routes();return 0;}
        if(EQ(av[i],"-l"))listen=1;
        else if(!EQ(av[i],"-an")&&!EQ(av[i],"-a")&&!EQ(av[i],"-n"))return error("netstat [-an|-l|-rn]");
    }
    show();
    outs("RX bytes ");dec80(os->monitor->m->netRx,1);outs("  TX bytes ");dec80(os->monitor->m->netTx,1);putchar(10);
    puts80("Proto  Local address    Foreign address   State");
    /* CS and LANceGS release each foreground endpoint at command exit. */
    if(wiz)for(i=0;i<4;i++){
        base=0x400+256u*i;s=os->monitor->regread(base+3);
        if(!s||(listen&&s!=0x14&&s!=0x22))continue;
        found++;
        for(j=0;j<4;j++)address[j]=os->monitor->regread(base+12+j);
        endpointRow(s==0x22?"udp":s==0x42?"raw":"tcp",reg16(base+4),
                    (s==0x14||s==0x22)?0:address,reg16(base+16),
                    s==0x14?"LISTEN":s==0x22?"BOUND":s==0x17?"ESTABLISHED":
                    s==0x13?"INIT":s==0x15?"SYN_SENT":s==0x16?"SYN_RECV":
                    s==0x18?"FIN_WAIT":s==0x1b?"TIME_WAIT":s==0x1c?"CLOSE_WAIT":
                    s==0x1d?"LAST_ACK":"OPEN");
    }
    if(!found)puts80("No active sockets");
    if(!wiz)puts80("Ctrl-T shows live endpoints during a foreground session.");
    return 0;
}
