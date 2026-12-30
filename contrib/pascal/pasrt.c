/* Select the runtime object from calls actually emitted by pasgen.
 * The base build need not carry file handling or floating point. */
#include "passio.h"
static PassInput input;
static PassOutput dest;
static const char *selected;
static int translate(void)
{
    int c, n, mask = 0;
    static const char *names[] = {"/lib/parray.o", "/lib/pio.o",  "/lib/preal.o",
                                  "/lib/pboth.o",  "/lib/pset.o", "/lib/psetio.o",
                                  "/lib/pkey.o"};
    while ((c = in_byte(&input)) >= 0) {
        if (c != 'z')
            continue;
        n = in_byte(&input) - '0';
        c = in_byte(&input);
        if (c < 48 || c > 57)
            continue;
        if (n == 9 && c == 53)
            mask |= 8;
        if (n == 2 || (n == 3 && c == 48))
            mask |= 4;
        if (n == 1 || (n == 9 && c <= 52))
            mask |= 1;
        if (n >= 4 && n <= 6)
            mask |= 2;
    }
    if (mask == 8)
        mask = 6;
    else if (mask > 5)
        return pass_error("runtime combination") == 0;
    selected = names[mask];
    if (!dest.path)
        return 1;
    in_close(&input);
    if (!in_open(&input, names[mask]))
        return 0;
    while (input.offset < input.size) {
        n = input.size - input.offset;
        if (n > 512)
            n = 512;
        if (!in_read_at(&input, input.offset, input.data, n) ||
            !out_bytes(&dest, (char *)input.data, n))
            return 0;
        input.offset += n;
    }
    return 1;
}
#define PASS_MESSAGE "RUNTIME OK"
#ifdef PASCAL_X80
#define program copy_runtime
#include "entry.h"
#undef program
/* Select an existing object instead of copying it through the spool. */
int program(int argc, char **argv)
{
    static char line[144];
    if (argc != 4 || strcmp(argv[1], "-link"))
        return copy_runtime(argc, argv);
    if (strlen(argv[2]) > 45 ||
        (strcmp(argv[3], "/lib/poutput.o") && strcmp(argv[3], "/lib/pprof.o")))
        return 2;
    if (!in_open(&input, "/tmp/pcjob/g.c") || !translate())
        return pass_error("pascal: runtime");
    strcpy(line, "-X -o ");
    strcat(line, argv[2]);
    strcat(line, " ");
    strcat(line, selected);
    strcat(line, " /tmp/pcjob/g.o ");
    strcat(line, argv[3]);
    strcat(line, " /lib/pprint.a -lc /lib/pend.o");
    if (strlen(line)>125) return pass_error("pascal: link arguments");
    strcpy(os->arguments, line);
    os->command = "/bin/ld";
    os->monitor->m->refresh = 7;
    return 0;
}
#else
#include "entry.h"
#endif
