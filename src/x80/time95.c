/* ABI appel, sans fuseau local. Les programmes BRK utilisent BRK. */
#include "lib.h"
#include "time95.h"
int gettimeofday(Timeval95 *out,void *zone){
    u32 tick;
    (void)zone;
    if(!RTC->boot||!out)return -1;
    os->monitor->sample();
    if(!RTC->active){out->tv_sec=RTC->boot;out->tv_usec=0;return 0;}
    tick=RTC->snapUser+RTC->snapSys+RTC->snapIdle;
    out->tv_sec=RTC->boot+(tick>>10);
    out->tv_usec=((tick&1023)*1000000UL)>>10;
    return 0;
}
u32 time(u32 *out){
    Timeval95 t;
    if(gettimeofday(&t,0))return 0xffffffffUL;
    if(out)*out=t.tv_sec;
    return t.tv_sec;
}
