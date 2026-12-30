/* Bootstrap code uses the compact ABI and its fixed overlay layout. */
#define __PCC_CORE 1
/* BSD65 native declarations for the compiler, in K&R notation.
 * Field order follows sys.h, monitor.h and x80/abi.h. Unused service
 * pointers occupy one word each. This describes the table layout only.
 * Calling cc65 routines still requires a calling-convention adapter. */
typedef char u8;
typedef unsigned u16;
typedef unsigned long u32;
#define REGULAR 0100000
#include "../aout.h"
#include <stdlib.h>
struct filesystem {
    int (*mount)();
    u16 (*find)(), (*create)();
    int (*unlink)();
    u32 (*size)();
    u16 (*mode)(), (*read)(), (*write)();
    int (*truncate)(), (*list)();
};
struct metrics {
    u16 counters[26];  /* 13 unused 32-bit counters */
    u16 transfers[64];
    u8 logflags, lastsignal, lastexit, refresh;
};
struct monitor {
    u16 version;
    u8 timer, *capacity;
    struct metrics *m;
    char *tasks, *pages, *mapped, *bankmap;
};
struct xapi {
    struct filesystem **volume;
    int (*put)(), (*print)(), (*getinode)();
    u16 (*save)();
    int (*chmodx)();
    char *command, *arguments;
    u16 stream[5], disk[4], stats[10];
    u8 *banks;
    u16 reserved[11];  /* status through getkey, unused by PCC */
    int (*aux)(), (*replace)(), (*decimal)();
    char *shell;
    struct monitor *monitor;
};
extern struct xapi *os;
#define vol (*os->volume)
#define putchar(c) os->put(c)
#define outs(s) os->print(s)
extern int puts80(), dec80();
extern char *strstr(), *strrchr();
extern unsigned long strtoul();
