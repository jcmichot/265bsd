#include <setjmp.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
jump(p)
int *p;
{
    longjmp(p,7);
}
main()
{
    char *a,*b;
    int env[JMP_WORDS],n;
    a=malloc(700);
    b=malloc(200);
    if(!a || !b) return 1;
    strcpy(b,"heap");
    a[699]='Z';
    n=setjmp(env);
    if(!n) jump(env);
    printf("%s %c %d\n",b,a[699],n);
    free(a);
    free(b);
    a=malloc(1200);
    if(a)puts("REUSED");
}
