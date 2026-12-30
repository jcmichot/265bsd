/* Use a wall clock if available. Report cumulative payload bytes/sec. */
static u8 verbose;
static u32 startedAt;
static u32 secondsNow(void)
{
    RTC->readWall=1;
    mon->sample();
    if(RTC->wall) return RTC->wall;
    if(RTC->active || RTC->started) return RTC->last+1;
    return 0;
}
static void reportRate(u32 bytes)
{
    u32 now=secondsNow();
    dec80(bytes,1);
    putchar('/');
    dec80(expected,1);
    if(startedAt && now>startedAt){
        outs(" B  ");
        dec80(bytes/(now-startedAt),1);
        puts80(" B/s");
    }else puts80(" B  N/A");
}
