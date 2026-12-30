/* The kernel dispatches network commands here on CS8900A and LANceGS.
 * Use the same rc.conf parser as the W5100 client. The card-specific
 * driver has a static local /24 and cannot acquire a DHCP lease. */
#include "lib.h"
#define metrics (os->monitor->m)
#include "cschain.inc"
#include "../kernel-src/rcsetting.inc"

static int startup(int argc, char **argv)
{
    u16 inode, length;
    char *mode;

    if (os->ids[*os->suDepth].uid) {
        puts80("ROOT ONLY");
        return 1;
    }
    if (argc == 1) {
        puts80("DHCP requires W5100; use ifconfig IP");
        return 1;
    }
    if (argc != 2 || strcmp(argv[1], "-r")) {
        puts80("usage: dhcp [-r]");
        return 2;
    }
    inode = vol->find("/etc/rc.conf");
    if (!inode) return 0;
    length = vol->read(inode, 0, RCFILE, 1024);
    if (!length || length >= 1024 || length != vol->size(inode)) {
        puts80("Cannot read /etc/rc.conf");
        return 1;
    }
    RCFILE[length] = 0;
    mode = unquote(setting("ifconfig_ue0"));
    if (!*mode || !strcmp(mode, "NO")) return 0;
    puts80("ue0 requires W5100; use ifconfig IP");
    return 1;
}

int program(int argc,char **argv){
    char *name=strrchr(argv[0],'/');
    int i;
    name=name?name+1:argv[0];
    if(!*os->cs)return 1;
    if(!strcmp(name,"dhcp"))return startup(argc,argv);
    if(strcmp(name,"ifconfig")&&strcmp(name,"ping")&&
       strcmp(name,"udp")&&strcmp(name,"tcp"))
        return route(name,argc,argv);
    strcpy(nextArgs,name);
    for(i=1;i<argc;i++){
        if(strlen(nextArgs)+strlen(argv[i])+2>sizeof nextArgs)return 2;
        strcat(nextArgs," ");
        strcat(nextArgs,argv[i]);
    }
    strcpy(os->consoleLine,nextArgs);
    os->arguments=os->consoleLine;
    os->command="/bin/csdiag";
    metrics->refresh=7;
    return 0;
}
