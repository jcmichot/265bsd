/* NFS mtime and SMB LastWriteTime in UTC. */
static u32 modified;
static void pair(char *out,u8 n){out[0]='0'+n/10;out[1]='0'+n%10;}
static void showDate(void){
    static const u8 days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    char s[19];
    u16 year=1970,span;
    u32 day;
    u8 month=0;
    if(!modified){text("                - ");return;}
    day=modified/86400UL;
    for(;;){
        span=(year%4==0 && year!=2100)?366:365;
        if(day<span)break;
        day-=span;year++;
    }
    for(;;){
        u8 n=days[month]+(month==1 && span==366);
        if(day<n)break;
        day-=n;month++;
    }
    strcpy(s," 0000-00-00 00:00 ");
    pair(s+1,year/100);pair(s+3,year%100);
    pair(s+6,month+1);pair(s+9,day+1);
    pair(s+12,modified/3600%24);pair(s+15,modified/60%60);
    text(s);modified=0;
}
#ifdef DATE_SMB
#include "filetime.inc"
#endif
