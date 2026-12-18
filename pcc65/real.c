#include <stdio.h>
main()
{
    float a=1.5,b=1.25;
    b+=1;
    if(b<a) return 1;
    printf("%d %d %d %d %d\n",sizeof(float),(int)((a+b)*4),
        (int)((a-b)*8),(int)(a*6),(int)(b/0.5));
}
