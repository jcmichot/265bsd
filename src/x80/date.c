#include "lib.h"
#include "calendar.h"
#include "time95.h"
#include <ctype.h>
/* BSD numeric UTC input. Keep elapsed time independent of civil time.
 * The calendar card is only read. Its offset is lost on cold boot. */
static u8 monthDays(u16 year,u8 month){
    static const u8 days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return days[month-1]+(month==2&&year%4==0);
}
static u8 pair80(const char *p){
    return 10*(p[0]-'0')+p[1]-'0';
}
static u8 parseDate(char *s,u32 current,u32 *result){
    u16 y=1970,year,days=0;
    u8 m=1,month,day,hour,minute,second=0,n=0;
    u32 left=current/86400UL;
    while(s[n]>='0'&&s[n]<='9')n++;
    if(s[n]){
        if(s[n]!='.'||strlen(s+n)!=3||!isdigit(s[n+1])||!isdigit(s[n+2]))return 0;
        second=pair80(s+n+1);
    }
    if(n<4||n>12||(n&1)||(!current&&n<10))return 0;
    while(left>=365+(y%4==0)){left-=365+(y%4==0);y++;}
    while(left>=monthDays(y,m)){left-=monthDays(y,m);m++;}
    year=y;month=m;day=left+1;
    if(n==12)year=100*pair80(s)+pair80(s+2);
    if(n==10){year=pair80(s);year+=year<70?2000:1900;}
    if(n>=8)month=pair80(s+n-8);
    if(n>=6)day=pair80(s+n-6);
    hour=pair80(s+n-4);minute=pair80(s+n-2);
    if(year<1970||year>2069||!month||month>12||!day||
       day>monthDays(year,month)||hour>23||minute>59||second>59)return 0;
    for(y=1970;y<year;y++)days+=365+(y%4==0);
    for(m=1;m<month;m++)days+=monthDays(year,m);
    *result=(days+day-1)*86400UL+hour*3600UL+minute*60+second;
    return *result!=0;
}
static int civilDate(int argc,char **argv){
    Timeval95 tv;
    u32 current=0,wanted,base,delta;
    u8 epoch=0;
    char reordered[16],*arg;
    u16 n;
    RTC->readWall=1;
    if(!gettimeofday(&tv,0)){
        current=tv.tv_sec;
        if(RTC->active&&RTC->wall)current=RTC->wall+RTC->adjustment;
    }
    if(argc>1&&!strcmp(argv[1],"-u")){argc--;argv++;}
    if(argc==2&&!strcmp(argv[1],"+%s"))epoch=1;
    else if(argc>1){
        /* -s selects the traditional month-first ordering explicitly.
         * Never reinterpret a malformed BSD date as another year. */
        arg=argv[1];
        if(argc==3&&!strcmp(arg,"-s")){
            arg=argv[2];
            n=strcspn(arg,".");
            if((n==10||n==12)&&strlen(arg)<sizeof(reordered)){
                memcpy(reordered,arg+8,n-8);
                memcpy(reordered+n-8,arg,8);
                strcpy(reordered+n,arg+n);
                arg=reordered;
                argc--;
            }else if(n==8)argc--;
        }
        if(argc!=2||!parseDate(arg,current,&wanted)){
            puts80("usage: date [-u] [[[[cc]yy]mm]dd]HHMM[.ss] | +%s | -s mmddHHMM[yy[yy]][.ss]");
            return 2;
        }
        os->monitor->sample();
        base=wanted;
        if(RTC->active){
            base-=RTC->last;
            delta=base-RTC->boot;
            RTC->started+=delta;
        }
        RTC->adjustment+=wanted-current;
        RTC->boot=base;
        current=wanted;
    }
    if(!current){puts80("clock unavailable");return 1;}
    if(epoch){dec80(current,1);putchar(10);}
    else{calendar80(current,1);puts80(" UTC");}
    return 0;
}
int program(int argc,char **argv){
    Timeval95 t;
    u32 start;
    u16 n;
    char *name=strrchr(argv[0],'/');
    name=name?name+1:argv[0];
    if(strcmp(name,"sleep"))return civilDate(argc,argv);
    if((!RTC->active||strcmp(name,"sleep"))&&gettimeofday(&t,0)){puts80("clock unavailable");return 1;}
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
    }
    return 0;
}
