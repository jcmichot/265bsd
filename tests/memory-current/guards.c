#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <xmem.h>

/* Deliberate invalid accesses in disposable test images only. Each
 * fatal case must stop before the sentinel at the end of main. */
main()
{
    char *p, *q, *mode;
    int a, b;
    mode = (char *)0x9d00;
    p = malloc(17);
    if (!p) return 1;
    if (*mode == 'o') { p[17] = 0; free(p); }
    if (*mode == 'u') { p[-1] = 0; free(p); }
    if (*mode == 'd') { free(p); free(p); }
    if (*mode == 'i') free(p+1);
    if (*mode == 'r') realloc(p+1, 21);
    if (*mode == 'm') { p[-4] = 0; free(p); }
    if (*mode == 'l') {
        q = malloc(35);
        if (!q) return 2;
        puts80("clean exit");
        return 0;
    }
    if (*mode == 'e') { p[17] = 0; return 0; }
    if (*mode == 's') { free(p); }
    if (*mode == 'a') {
        p[1] = 45;
        p[15] = 46;
        free(p);
        if ((p[0]&255)!=221 || (p[16]&255)!=221) return 3;
        if (p[1]!=45 || p[15]!=46) return 4;
        if (malloc(8192) || errno!=ENOMEM) return 5;
        if (calloc(32767,3) || errno!=ENOMEM) return 6;
        a = xmalloc(20,0);
        if (!a || xfree(a)) return 7;
        b = xmalloc(20,0);
        if (!b || a==b || xfree(a)!=-1 || errno!=EFAULT) return 8;
        if (xread(b,4096,1,0,0)!=-1 || errno!=EFAULT || xfree(b)) return 9;
        puts80("guards passed");
        return 0;
    }
    puts80("UNEXPECTED SURVIVAL");
    return 99;
}
