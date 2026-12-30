/* Mount and cache misses share one canonical endpoint description. */
static u8 remoteStart(char *spec){
    char *end;
#ifdef SMB
    if(strncmp(spec,"//",2))return 0;
    spec+=2;
    end=strchr(spec,'/');
    if(!end||!end[1])return 0;
    *end++=0;
    server=spec;
    share=end;
    local=49152u+(++U16(0x6566)&8191);
#else
    u32 service;
    end=strchr(spec,' ');
    if(!end)return 0;
    *end++=0;
    service=strtoul(end,&end,10);
    if(!service||service>65535||*end++!=' '||*end!='/')return 0;
    local=900;
#endif
    if(!*os->cs||!parse(spec,host)||memcmp(host,ipaddr,3)||!host[3]||
       host[3]==255||host[3]==ipaddr[3]||!init()||!arpRequest()||!awaitPacket(0))return 0;
#ifdef SMB
    return dial(445)&&login()&&attach();
#else
    memcpy(n3Host,host,4);
    n3Begin(0);
    n3Opaque(end,strlen(end));
    return n3RPC((u16)service,1536)&&n3Handle(n3Root);
#endif
}
static void remoteStop(void){
#ifdef SMB
    if(ack)segment(17,0,0);
#endif
}
