/* Remove only the known intermediate files of a completed native job. */
#include "lib.h"
#include <string.h>
int program(int argc, char **argv)
{
    static const char *items[] = {"a","l", "i", "d", "f", "t", "b", "raw","g.c", "g.o", "p.o", "r.o"};
    char path[24];
    unsigned i;
    (void)argc;
    (void)argv;
    for (i = 0; i < sizeof(items) / sizeof(items[0]); i++) {
        strcpy(path, "/tmp/pcjob/");
        strcat(path, items[i]);
        if (vol->find(path) && !vol->unlink(path, 0))
            return 2;
    }
    return 0;
}
