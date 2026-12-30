#include <stdio.h>
main()
{
    int a[4]={1,2,3};
    int i,s;
    i=0;s=0;
again:
    s=s+a[i];
    i++;
    if(i<4)goto again;
    printf("%d %d %d\n",s,a[3],sizeof(a));
}
