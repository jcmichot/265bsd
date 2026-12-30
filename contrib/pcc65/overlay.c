#include <stdio.h>
typedef union { double x; int w[4]; } Test;
main()
{
    Test u;
    u.x=1.5;
    if(!u.x) return 1;
    u.x*=2;
    printf("%d %d %d %d\n",sizeof(Test),sizeof(u.x),(int)u.x,u.w[3]);
}
