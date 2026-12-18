#include <stdio.h>
typedef unsigned int word;
union half { word x; char b[2]; };
main(){
    union half u;
    word n;
    n=60000;
    u.x=513;
    printf("%u %u %u %d %d %d %d\n",n/3,n%7,n>>1,n>4,u.b[1],sizeof(u),sizeof("abc"));
}
