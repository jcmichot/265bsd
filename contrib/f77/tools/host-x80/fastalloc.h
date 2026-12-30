/* Simulate the available bytes, not the actual 65C02 address space.
 * F77_MOCK_FREE sets the dynamic arena budget for each pass. */
#ifndef F77_MOCK_FAST_H
#define F77_MOCK_FAST_H
#include <stdlib.h>
static unsigned int fast_budget,fast_used;
static unsigned char *fast_area;
static void fastinit(void)
{
    const char *s=getenv("F77_MOCK_FREE");
    fast_budget=s?(unsigned int)atoi(s):8192;
    fast_used=0;fast_area=malloc(fast_budget);
}
#define fastmark() (0xc000u-fast_budget+fast_used)
static void *fastalloc(unsigned int n)
{
    void *p;
    if(!fast_area||!n||n>fast_budget-fast_used)return 0;
    p=fast_area+fast_used;fast_used+=n;return p;
}
#endif
