/* Each path operation uses the kernel PATH window. Validate lengths before
 * the first change so an oversized argument cannot truncate the list. */
#include "io.h"
extern u8 pathop(void);
#ifdef CMD_mkdir
#define PROGRAM_NAME "mkdir"
#define OPERATION 1
#elif defined(CMD_rmdir)
#define PROGRAM_NAME "rmdir"
#define OPERATION 2
#else
#define PROGRAM_NAME "rm"
#define OPERATION 0
#endif
#include "argv.h"

static int program(int argc, char **argv)
{
    int i;
    if (argc < 2) error("BAD NAME");
    for (i = 1; i < argc; ++i)
        if (!*argv[i] || strlen(argv[i]) > 47) error("BAD NAME");
    for (i = 1; i < argc; ++i) {
        strcpy(PATH, argv[i]);
        FD = OPERATION;
        if (pathop()) error("READ ONLY");
    }
#ifdef CMD_rm
    puts65("REMOVED");
#endif
    return 0;
}
