#include <stdio.h>
main()
{
    int a[4];
    int *p;
    p = a;
    if ((p+3)-p == 3)
        puts80("KROK");
    else
        printf("observed %d\n",(p+3)-p);
    return 0;
}
