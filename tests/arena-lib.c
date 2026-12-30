#include <arena.h>
main()
{
    int arena[3], h;
    char data[32], *p, *mark;
    if (!fastinit(arena,data,32)) return 1;
    p=fastalloc(arena,8);
    if (p!=data) return 2;
    mark=fastmark(arena);
    if (mark!=data+8) return 3;
    if (!fastalloc(arena,24) || fastalloc(arena,1)) return 4;
    if (!fastrelease(arena,mark) || fastalloc(arena,24)!=mark) return 5;
    if (fastalloc(arena,0) || fastalloc(arena,-1)) return 6;
    puts("LOCAL OK");
    h=faralloc(32,1);
    if (!h) return 7;
    data[0]=42;
    data[7]=19;
    if (farwrite(h,data,8,-4,0)!=8) return 8;
    data[0]=0;
    data[7]=0;
    if (farread(h,data,8,-4,0)!=8 || data[0]!=42 || data[7]!=19) return 9;
    if (farread(h,data,8,31,1)!=-1) return 10;
    if (farram(h)) puts("RAM");
    if (farfree(h) || farram(h)!=-1) return 11;
    puts("FAR OK");
    return 0;
}
