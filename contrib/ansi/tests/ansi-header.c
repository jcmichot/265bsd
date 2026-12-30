#include <stddef.h>
#include <limits.h>
#ifndef __PCC_ANSI__
#error Not ANSI
#endif
int f(int x) {return x+CHAR_BIT;}
int main(void) {
    size_t n=2;
    if(f(n)==10 && NULL==0) puts80("KROK");
    return 0;
}
