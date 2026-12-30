#include <stdio.h>
typedef double real64;
main()
{
    real64 a=1.6777216e7,b=15E-1;
    double c;
    c=a+1;
    printf("%d %d %d %d %d %d\n",sizeof(double),sizeof(c),
        (int)(c-a),(int)(b*6),(int)(c/a),(int)(-b*4));
}
