#include <stdio.h>
main()
{
    long a=70000L,b;
    b=a*3L+9L;
    printf("%d %d %d %d\n",sizeof(long),b>200000L,(int)(b/1000L),(int)(b%1000L));
}
