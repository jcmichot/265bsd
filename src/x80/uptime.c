/* Le moniteur ne tient pas de fichier utmp. La console ne donne pas
 * d'information sur le nombre de connexions distantes. */
#include "lib.h"
#include "calendar.h"


int program(int argc,char **argv){
    u32 seconds,now,days;
    u8 i,h;
    const Monitor *k=os->monitor;
    RTC->readWall=1;
    k->sample();
    if(!RTC->started&&!RTC->active){
        puts80("uptime N/A (no continuous clock)  load N/A");
        return 0;
    }
    seconds=RTC->last+(RTC->active?RTC->boot-RTC->started:0);
    now=RTC->active?RTC->boot+RTC->last:RTC->boot;
    if(RTC->active&&RTC->wall)now=RTC->wall+RTC->adjustment;
    if(!RTC->started)outs("up ");
    else {
    h=now/3600%24;
    dec80(h%12?h%12:12,2);putchar(':');two(now/60%60);
    outs(h<12?"AM  up ":"PM  up ");
    }
    days=seconds/86400UL;
    if(days){
        dec80(days,1);
        outs(days==1?" day, ":" days, ");
    }
    two(seconds/3600%24);putchar(':');two(seconds/60%60);
    putchar(':');two(seconds%60);
    outs("  load averages: ");
    for(i=0;i<3;i++){
        if(i)outs(", ");
        dec80(RTC->load[i]>>16,1);
        putchar('.');two(((RTC->load[i]&65535)*100)>>16);
    }
    putchar(10);
    return 0;
}
