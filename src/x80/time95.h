#ifndef BSD65_TIME95
#define BSD65_TIME95
typedef struct { u32 tv_sec,tv_usec; } Timeval95;
u32 time(u32 *out);
int gettimeofday(Timeval95 *out,void *zone);
#endif
