/* A wide executable must have A_CALL alone. Route before loading it. */
#include "lib.h"
int program(int argc,char **argv){
    if(strlen(os->arguments)>=160)return 2;
    strcpy(os->consoleLine,os->arguments);
    os->arguments=os->consoleLine;
    os->command=*os->cs?"/lib/csrsync":"/lib/wrsync";
    os->monitor->m->refresh=7;
    return 0;
}
