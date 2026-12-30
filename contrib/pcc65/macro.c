#include <stdio.h>
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define SQUARE(n) ((n)*(n))
#if defined(MAX) && !defined(UNKNOWN)
main()
{
    printf("MACRO %d\n",MAX(4,SQUARE(7)));
}
#endif
