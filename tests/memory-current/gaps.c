#include <stdlib.h>
#include <unistd.h>

/* Exercise odd lengths, both neighbours of a hole and a 512-byte clear. */
main()
{
    char *start, *a, *b, *c, *d;
    start = sbrk(0);
    a = realloc(0, 257);
    b = malloc(255);
    c = malloc(103);
    if (!a || !b || !c) return 1;
    a[0] = 91;
    a[256] = 92;
    b[200] = 93;
    c[102] = 94;
    free(b);
    free(a);
    d = calloc(16, 32);
    if (d != a || d[0] || d[256] || d[462] || c[102] != 94) return 2;
    if (realloc(d,0)) return 3;
    free(c);
    if (sbrk(0) != start) return 4;
    a = malloc(81);
    if (!a || realloc(a,513) != a) return 5;
    a[512] = 85;
    if (realloc(a,0) || sbrk(0) != start) return 6;
    if (malloc(0) || calloc(0,10) || calloc(256,256)) return 7;
    free(0);
    puts80("gaps passed");
    return 0;
}
