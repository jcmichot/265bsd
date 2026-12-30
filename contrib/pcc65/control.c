#include <stdio.h>
#include <ctype.h>
int start=9;
fact(n)
int n;
{
    if(n<2) return 1;
    return n*fact(n-1);
}
main()
{
    int n;
    n=start;
    do {
        n--;
        if(n==6)continue;
        if(n==5)break;
    } while(n>0);
    if(isalpha('a') && !isdigit('b'))
        printf("%c %d %d %d\n",toupper('q'),fact(n),-17/3,17%3);
}
