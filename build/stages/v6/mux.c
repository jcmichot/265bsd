/* Route only network mounts. Keep the W5100 entry and its argument ABI. */
#include "lib.h"
int program(int argc,char **argv){
    char *args=os->arguments;
    if(*os->cs){
        if(strlen(args)>=160)return 1;
        memmove(os->consoleLine,args,strlen(args)+1);
        os->arguments=os->consoleLine;
        os->command=CRYSTAL;
    }else os->command=ORIGINAL;
    os->monitor->m->refresh=7;
    return 0;
}
