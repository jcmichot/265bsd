/* Classic BRK probe. Use only the 0.27.38 syscall window and the installed ABI.
 * Values in sample.h come from the same deterministic f16 as banc/run.py. */
#include "io.h"
#include "sample.h"
extern u8 closefd(void), seekfd(void), posixfd(void);

static u16 metadata(u8 op, u8 fd) {
    FD = op;
    COUNT = fd;
    if (posixfd())
        error(op ? "FSTAT FAILED" : "STAT FAILED");
    if (*(u32 *)(BUF + 14) != 16384UL)
        error("BAD SIZE");
    if (*(u16 *)(BUF + 4) != 0100444)
        error("BAD MODE");
    return *(u16 *)(BUF + 2);
}
static void check(u8 fd, u32 pos, const u8 *sample, u8 count) {
    u8 n;
    FD = fd;
    *(u32 *)BUF = pos;
    if (seekfd())
        error("SEEK FAILED");
    while (count) {
        FD = fd;
        COUNT = count;
        n = getfd();
        if (!n || n > count || memcmp(BUF, sample, n))
            error("WRONG DATA");
        sample += n;
        count -= n;
    }
}
int entry(void) {
    u8 fd;
    u16 inode;
    if (!*args || strlen(args) > 47)
        error("BAD ARG");
    strcpy(PATH, args);
    inode = metadata(0, 0);
    fd = openfile(args, 0);
    if (!inode || metadata(1, fd) != inode)
        error("BAD INODE");
    check(fd, 507, crossing, sizeof(crossing)); /* two V7 sectors */
    check(fd, 16377, tail, sizeof(tail));
    FD = fd;
    COUNT = 16;
    if (getfd() != 0)
        error("MISSING EOF");
    check(fd, 0, first, sizeof(first)); /* backwards */
    FD = fd;
    if (closefd())
        error("CLOSE FAILED");
    FD = fd;
    COUNT = 1;
    if (getfd() != 255)
        error("STALE FD");
    strcpy(PATH, args);
    FD = 1;
    if (openfd() != 255)
        error("WRITE ALLOWED");
    puts65("BRK STAT OPEN FSTAT SEEK READ EOF CLOSE RO OK");
    flush();
    return 0;
}
