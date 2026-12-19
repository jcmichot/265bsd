#include <stdlib.h>
#include <unistd.h>

/* A new slot must calculate the same break and own its allocation list. */
main()
{
    int pid;
    char *a, *base;
    pid = fork();
    if (pid < 0) return 1;
    base = sbrk(0);
    a = malloc(513);
    if (!a) return 2;
    a[512] = 63;
    if (!pid) {
        a[512] = 12;
        free(a);
        if (sbrk(0) == base) puts80("child passed");
        return 0;
    }
    if (wait() != pid || a[512] != 63) return 3;
    free(a);
    if (sbrk(0) == base) puts80("parent passed");
    return 0;
}
