/* Native x80 entry for the make-based sequential compiler driver.
 * The kernel's overlay operation releases this program before make starts. */
#include "dispatch.h"
#include <string.h>

static int path_ok(const char *s)
{
    unsigned char n = 0, c;
    while ((c = *s++) != 0) {
        if (++n > 45)
            return 0;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '/' || c == '.' || c == '_' || c == '-'))
            return 0;
    }
    return n != 0;
}
int program(int argc, char **argv)
{
    char input[46], output[46];
    const char *src, *dst;
    int model = 0, recipe;
    /* Explicit modes apply to the entire source, including binary files. */
    if (argc > 2 && (!strcmp(argv[1], "-w") || !strcmp(argv[1], "-s"))) {
        model = argv[1][1] == 'w' ? 1 : -1;
        argc--;
        argv++;
    }
#ifdef RUN_MAKE
    if (argc != 2) {
        puts80("usage: pix/pxp source.p");
        return 2;
    }
    src = argv[1];
    dst = "/tmp/pxrun";
#else
    if (argc == 2 || argc == 3) {
        src = argv[1];
        dst = argc == 2 ? "a.out" : argv[2];
    } else if (argc == 4 && !strcmp(argv[1], "-o")) {
        src = argv[3];
        dst = argv[2];
    } else if (argc == 4 && !strcmp(argv[2], "-o")) {
        src = argv[1];
        dst = argv[3];
    } else {
        puts80("usage: pc [-w|-s] [-o output] source.p");
        return 2;
    }
#endif
    if (!path_ok(src) || !path_ok(dst) || dst[0] == '-' || src[0] == '-') {
        puts80("pc: invalid path");
        return 2;
    }
    if (vol->find(dst) || vol->find("/tmp/pcjob")) {
        puts80("pc: output or spool exists");
        return 2;
    }
    strcpy(input, src);
    strcpy(output, dst);
    recipe = numeric_recipe(input, model);
#ifndef RUN_MAKE
    if (recipe == 3)
        strcpy(os->arguments, "-B -f /lib/pcplus.mk SRC=");
    else if (recipe == 1)
        strcpy(os->arguments, "-B -f /lib/pcnum.mk SRC=");
    else if (recipe == 2)
        strcpy(os->arguments, "-B -f /lib/pcfile.mk SRC=");
    else
        strcpy(os->arguments, "-B -f /lib/pc.mk SRC=");
#elif defined(NUM_RUN)
    if (recipe == 3)
        strcpy(os->arguments, "-B -f /lib/pixplus.mk SRC=");
    else if (recipe == 1)
        strcpy(os->arguments, "-B -f /lib/pixnum.mk SRC=");
    else if (recipe == 2)
        strcpy(os->arguments, "-B -f /lib/pixfile.mk SRC=");
    else
        strcpy(os->arguments, RUN_MAKE);
#else
    if (recipe) {
        puts80("pxp: numeric profiling unavailable");
        return 2;
    }
    strcpy(os->arguments, RUN_MAKE);
#endif
    strcat(os->arguments, input);
    strcat(os->arguments, " OUT=");
    strcat(os->arguments, output);
    os->command = "/bin/make";
    os->monitor->m->refresh = 7;
    return 0;
}
