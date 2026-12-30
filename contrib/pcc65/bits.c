#include <stdio.h>
struct fields { unsigned a:3,b:9,c:4; };
main(){
    struct fields v;
    v.a=5;
    v.b=400;
    v.c=14;
    v.a++;
    printf("%d %d %d %d\n",sizeof(v),v.a,v.b,v.c);
}
