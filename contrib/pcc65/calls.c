#include <stdio.h>
typedef double Real;
Real combine(a,b,n)
Real a,b;
int n;
{
    return a+b*n;
}
long add(a,b)
long a,b;
{
    return a+b;
}
main()
{
    Real x;
    x=combine(1.5,2.25,4);
    printf("%d %d %d\n",(int)(x*2),(int)(add(70000L,3)-70000L),
        (int)combine(x,combine(1,2,3),2));
}
