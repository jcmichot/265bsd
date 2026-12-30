/* A foreground TCP or UDP command owns its endpoints until it exits.
 * Use the same numeric display for Ctrl-T and the hardware socket table. */
static void socketIP(const u8 *a){
    u8 i;
    for(i=0;i<4;i++){if(i)putchar('.');dec80(a[i],1);}
}
static void endpointRow(const char *proto,u16 portNumber,const u8 *ip,u16 portPeer,
                        const char *status){
    outs(proto);outs("    ");socketIP(os->ip4);putchar(':');dec80(portNumber,1);
    outs("   ");
    if(ip){socketIP(ip);putchar(':');dec80(portPeer,1);}
    else outs("*:*");
    outs("   ");puts80(status);
}
