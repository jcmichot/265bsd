#include <stdarg.h>
int sum(int n, ...) {
    va_list ap;
    int a,b,c;
    va_start(ap,n);
    a=va_arg(ap,int);
    b=va_arg(ap,int);
    c=va_arg(ap,int);
    va_end(ap);
    return n+a+b+c;
}
int main(void) {
    if(sum(3,10,12,17)==42) puts80("KROK");
    return 0;
}
