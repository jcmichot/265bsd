#include <stdlib.h>
#include <unistd.h>
main()
{
    char *a, *b, *c, *base;
    base = sbrk(0);
    if (sbrk(100) != base || sbrk(0) != base+100) return 1;
    if (sbrk(-100) != base+100 || brk(base)) return 2;
    puts80("break ok");
    a = malloc(240);
    if (!a) return 7;
    a[239] = 18;
    free(a);
    b = calloc(24,10);
    if (b != a || b[239]) return 8;
    free(b);
    a = malloc(1500);
    b = calloc(24, 10);
    if (!a || !b || b[239]) return 3;
    a[1499] = 37;
    c = realloc(a, 1700);
    if (!c || c == a || c[1499] != 37) return 4;
    puts80("move ok");
    if (realloc(c,8192) || c[1499] != 37 || calloc(1024,65)) return 5;
    if (realloc(c,50) != c || brk(base) != -1) return 6;
    free(b);
    free(c);
    if (sbrk(0) == base && !malloc(8192)) puts80("heap passed");
    return 0;
}
