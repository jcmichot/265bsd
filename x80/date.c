#include "lib.h"
#include "calendar.h"
#include "time95.h"
int program(int argc,char **argv){
    Timeval95 t;
    u32 start;
    u16 n;
    char *name=strrchr(argv[0],'/');
    name=name?name+1:argv[0];
    if(strcmp(name,"sleep"))RTC->readWall=1;
    if((!RTC->active||strcmp(name,"sleep"))&&gettimeofday(&t,0)){puts80("clock unavailable");return 1;}
    if(RTC->active&&RTC->wall)t.tv_sec=RTC->wall;
    if(!strcmp(name,"sleep")){

        if(argc!=2||!(n=atoi(argv[1]))||n>32767){
            puts80("usage: sleep 1..32767");return 2;
        }
        if(!RTC->active){
            /* Echantillonnage a la seconde. Eviter de maintenir HOLD
             * en permanence sur la puce pendant une attente. */
            extern void delay50(void);
            u16 guard=0;
            start=RTC->last;
            do{
                if(REG(0xc000)==0x83){REG(0xc010)=0;return 130;}
                delay50();
                os->monitor->sample();
                if(++guard>2000){puts80("RTC stalled");return 1;}
                if(RTC->last>start){
                    if(RTC->last-start>=n)return 0;
                    n-=RTC->last-start;start=RTC->last;guard=0;
                }
            }while(1);
        }
        start=RTC->snapUser+RTC->snapSys+RTC->snapIdle;
        RTC->idle=1;
        do{
            if(REG(0xc000)==0x83){REG(0xc010)=0;RTC->idle=0;return 130;}
            os->monitor->sample();
        }while(RTC->snapUser+RTC->snapSys+RTC->snapIdle-start<1024UL*n);
        RTC->idle=0;
    }else if(argc==2&&!strcmp(argv[1],"+%s")){
        dec80(t.tv_sec,1);putchar(10);
    }else{
        calendar80(t.tv_sec,1);puts80(" UTC");
    }
    return 0;
}
