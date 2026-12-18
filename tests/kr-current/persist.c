#include <stdio.h>
next()
{
    static int n;
    n = n+1;
    return n;
}
main()
{
    int a,b;
    a = next();
    b = next();
    if (a == 1 && b == 2)
        puts80("KROK");
    else
        printf("observed %d %d\n",a,b);
    return 0;
}
