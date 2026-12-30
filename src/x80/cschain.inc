/* The kernel routes A_NET applications to csrt on a CS-only machine.
 * Chain to a protocol overlay, using the existing X80 loader contract.
 * Use the bounded console buffer for overlay handoff. */
static char nextArgs[160];
static int named(char *p){
    for(;*p;p++)if(*p!='.'&&(*p<'0'||*p>'9'))return 1;
    return 0;
}
static int forward(char *module,char *ip,char *method,char *src,char *dst,u16 room){
    u16 bytes=strlen(ip)+strlen(method)+strlen(src)+strlen(dst)+3;
    if(bytes>room||bytes>=sizeof nextArgs||!*ip||!*method||!*src||!*dst)return 1;
    nextArgs[0]=0;
    if(!strcmp(module,"/bin/csget")&&named(ip)){
        if(bytes+8>=sizeof nextArgs)return 1;
        strcpy(nextArgs,"getaddr ");
        module="/lib/csinet";
    }
    strcat(nextArgs,ip);strcat(nextArgs," ");strcat(nextArgs,method);
    strcat(nextArgs," ");strcat(nextArgs,src);strcat(nextArgs," ");strcat(nextArgs,dst);
    strcpy(os->consoleLine,nextArgs);os->arguments=os->consoleLine;
    os->command=module;
    metrics->refresh=7;
    return 0;
}
#include "routefiles.inc"
#include "ftpargs.inc"
static int route(char *name,int ac,char **av){
    if(ac<2)return 2;
    return !strcmp(name,"wget")?fetch(ac,av):files(name,ac,av);
}
