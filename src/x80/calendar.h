/* Horloge reglee en UTC. Calendrier V7 dans la plage 1970..2069. */
static void two(u8 n){
    putchar('0'+n/10);
    putchar('0'+n%10);
}
static void calendar80(u32 stamp,u8 full){
    static const u8 lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    u16 days=stamp/86400UL,year=1970,span;
    u8 month=0;
    for(;;){
        span=365+(!(year%4)&&(year%100||!(year%400)));
        if(days<span)break;
        days-=span;year++;
    }
    for(;;){
        span=lengths[month]+(month==1&&!(year%4)&&(year%100||!(year%400)));
        if(days<span)break;
        days-=span;month++;
    }
    dec80(year,4);putchar('-');two(month+1);putchar('-');two(days+1);
    putchar(' ');two(stamp/3600%24);putchar(':');two(stamp/60%60);
    if(full){putchar(':');two(stamp%60);}
}
