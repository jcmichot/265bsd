/* Pass a bounded command to the standard PCC option translator. */
#include "lib.h"
#include <string.h>

int program(int argc, char **argv)
{
    char command[126];
    int i;
    strcpy(command, "-ansi");
    for (i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--ansi") || !strcmp(argv[i], "-ansi"))
            continue;
        if (strlen(command) + strlen(argv[i]) + 2 > sizeof(command)) {
            puts80("c89: argument list too long");
            return 1;
        }
        strcat(command, " ");
        strcat(command, argv[i]);
    }
    if (strlen(command) == 5) {
        puts80("usage: c89 [--ansi] [options] file.c");
        return 1;
    }
    strcpy(os->arguments, command);
    os->command = "/lib/ccmode";
    os->monitor->m->refresh = 7;
    return 0;
}
