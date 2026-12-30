/* The probe owns the final four sectors of the BRK32 arena. Each one
 * alternates between a hole and a single nonzero byte. The Python test
 * samples the complete 2 KiB range before and after each yield. */
#include "io.h"
#include "brk32.h"

#define ARENA ((u8 *)0x8000)
#define LIMIT ((u8 *)0x8800)
#define ENV ((char *)0x9b00)
#define ENV_VECTOR ((char **)0x9da8)
#define RULER "012345678901234567890123456789012345678901234567890123456789"

extern void __fastcall__ mark(u8 id);
static char *av[] = {"holes", "verify", "one", "two", "three", "four", "five", 0};
/* Force the last fields into the second page of the environment. */
static char *ev[] = {"A=alpha", "B=beta", "C=" RULER RULER RULER RULER,
                    "D=delta", "E=epsilon", "F=omega", 0};

static int replaced(void) {
    char *s = ENV;
    u8 i;

    if (strcmp(args, "verify one two three four five")) error("HOLES ARGS");
    for (i = 0; ev[i]; ++i) {
        if (ENV_VECTOR[i] != s || strcmp(s, ev[i])) error("HOLES ENV");
        s += strlen(s) + 1;
    }
    if (*s || ENV_VECTOR[i]) error("HOLES TERMINATOR");
    mark(3);  /* New process image must not see the old heap. */
    return 39;
}

int entry(void) {
    static const u16 positions[] = {0, 512 + 255, 1024 + 256, 1536 + 511};
    int child;
    u8 turn, tag, i;

    if (*args) return replaced();
    if ((u16)sbrk(0) > (u16)ARENA || brk(LIMIT)) error("HOLES BREAK");
    memset(ARENA, 0, 2048);
    ARENA[2047] = 0x5d;  /* Last byte alone must keep this block live. */
    child = fork();
    if (child < 0) error("HOLES FORK");
    mark(child ? 1 : 2);
    if (ARENA[2047] != 0x5d) error("HOLES CLONE");
    for (turn = 0; turn < 6; ++turn) {
        tag = (child ? 0x40 : 0x80) + turn;
        /* The two processes use opposite assignment on the same turn. */
        for (i = 0; i < 4; ++i)
            ARENA[positions[i]] = ((turn ^ i ^ !child) & 1) ? tag : 0;
        mark(tag);
        mpyield();
        mark(tag + 8);
    }
    if (!child) {
        if (execve("/missing", av, ev) != -1) error("HOLES BAD EXEC");
        mark(4);  /* Failed execve must preserve the data. */
        execve("/holes", av, ev);
        error("HOLES EXEC");
    }
    if (mpwait() != child || FD != 39) error("HOLES WAIT");
    mark(5);  /* The replacement and exit must not disturb the parent. */
    puts65("HOLES OK");
    flush();
    return 0;
}
