/* Packet commands only. netconf.c owns DHCP and interface settings. */
#include "lib.h"
#define metrics (os->monitor->m)
#include "cschain.inc"
int program(int argc,char **argv){
    char *name=strrchr(argv[0],'/');
    int i;
    u8 session;
    name=name?name+1:argv[0];
    if(!*os->cs)return 1;
    if(!strcmp(name,"ftp")||!strcmp(name,"ftpcli")){
        return ftpArgs(argc,argv);
    }
    session=!strcmp(name,"telnet")||!strcmp(name,"telnetd")||
            !strcmp(name,"ftpd")||!strcmp(name,"listen");
    if(!session&&strcmp(name,"dns")&&strcmp(name,"nslookup")&&strcmp(name,"ifconfig")&&strcmp(name,"ping")&&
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
    if(session&&!strcmp(name,"telnet")&&argc>1&&named(argv[1]))
        os->command="/lib/csinet";
    else os->command=session?"/lib/sessions":(!strcmp(name,"dns")||!strcmp(name,"nslookup")||
                 (argc>1&&named(argv[1])))?"/lib/csinet":"/bin/csdiag";
    metrics->refresh=7;
    return 0;
}
