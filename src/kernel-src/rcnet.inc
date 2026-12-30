#include "rcsetting.inc"

/* 0 invalid, 1 finished, 2 continue with DHCP. */
static u8 configure(u8 *dns) {
    u16 ino=fs->find("/etc/rc.conf"),n;
    char *nic,*router,*ns;
    u8 address[4],netmask[4],gateway[4];
    if(!ino)return 1;
    n=fs->read(ino,0,RCFILE,1024);
    if(!n||n>=1024)return 0;
    RCFILE[n]=0;
    nic=setting("ifconfig_ue0");
    router=setting("defaultrouter");
    ns=setting("nameserver");
    nic=unquote(nic);
    if(!*nic||!strcmp(nic,"NO"))return 1;
    if(!slot||serial==3)return 0;
    cursor=unquote(ns);
    if(*cursor&&(!parseip(dns)||*cursor||!dns[0]))return 0;
    if(!strcmp(nic,"DHCP"))return 2;
    if(strncmp(nic,"inet ",5))return 0;
    cursor=nic+5;
    if(!parseip(address)||strncmp(cursor," netmask ",9))return 0;
    cursor+=9;
    if(!parseip(netmask)||*cursor)return 0;
    cursor=unquote(router);
    memset(gateway,0,4);
    if(*cursor&&strcmp(cursor,"NO")&&(!parseip(gateway)||*cursor))return 0;
    memcpy(ip,address,4);memcpy(mask,netmask,4);memcpy(gw,gateway,4);
    if(!init())return 0;
    if(dns[0]&&memcmp(dns,resolver,4)) {
        memcpy(resolver,dns,4);
        if(!saveDNS())return 0;
    }
    text("ue0 ");dotted(ip);emit(10);
    return 1;
}
