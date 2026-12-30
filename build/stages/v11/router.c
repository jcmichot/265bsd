/* Avoid loading the diagnostic driver and binding the CS twice for each
 * transfer. Forward only console diagnostics to the full implementation. */
#include "lib.h"
#define metrics (os->monitor->m)
#include "chain.inc"
int program(int argc,char **argv){
    char *name=strrchr(argv[0],'/');
    int i;
    name=name?name+1:argv[0];
    if(!*os->cs)return 1;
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
