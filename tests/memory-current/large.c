#include <xmem.h>
main()
{
    int h;
    char data[8];
    h = xmallocram(0,8);
    if (h) return 11;
    h = xmallocram(8192,0);
    if (h) {
        if (xram(h)!=1 || xfree(h)) return 12;
        puts80("RAM only OK");
    } else puts80("RAM unavailable");
    /* Exercise 8, 32 and 64 KiB before the mixed 1 MiB allocation. */
    h = xmalloc(8192,0);
    if (!h || xfree(h)) return 8;
    h = xmalloc(32768,0);
    if (!h || xfree(h)) return 9;
    h = xmalloc(0,1);
    if (!h || xfree(h)) return 10;
    h = xmalloc(0, 16);
    if (!h || xmalloc(0,16)) return 1;
    if (!xram(h)) puts80("disk only");
    if (xram(h)==1) puts80("one frame");
    if (xram(h)==2) puts80("two frames");
    if (xram(h)==36) puts80("36 frames");
    data[0] = 42;
    data[7] = 75;
    if (xwrite(h,data,8,8190,0)!=8) return 2;
    if (xwrite(h,data,8,-4,9)!=8) return 3;
    data[0] = 0;
    data[7] = 0;
    if (xread(h,data,8,8190,0)!=8 || data[0]!=42 || data[7]!=75) return 4;
    if (xread(h,data,8,0,1)!=8 || data[0] || data[7]) return 5;
    if (xread(h,data,8,-4,9)!=8 || data[0]!=42 || data[7]!=75) return 6;
    if (xread(h,data,8,-4,15)!=-1 || xfree(h) || xram(h)!=-1) return 7;
    h = xmalloc(0,2);
    if (xread(h,data,8,8190,0)==8 && !data[0] && !data[7]) puts80("large passed");
    return 0;
}
