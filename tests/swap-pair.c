/* Exercise both copies of a live BRK32 arena, including stack pages
 * below $9700 and the very last heap block. The test only accesses
 * memory owned by the program or reserved by the allocator. */
#include "io.h"
#include "brk32.h"

extern void __fastcall__ mark(u8 id);
static u8 bss[1031];
static u8 cookie = 0x6d;

#if OVTEST
/* Both functions start at $A000. Keep the CPU busy in the overlay long
 * enough to receive an IRQ, then verify the opcode stream still belongs
 * to the correct process. The unused final overlay byte is a sentinel. */
#pragma code-name ("OV0")
u8 first(void) {
    volatile u16 i;
    for (i = 0; i < 5000; ++i) {}
    return 0x35;
}
#pragma code-name ("OV1")
u8 second(void) {
    volatile u16 i;
    for (i = 0; i < 5000; ++i) {}
    return 0x71;
}
#pragma code-name ("CODE")
#define WINDOW_END (*(volatile u8*)0xbfff)
extern u8 closefd(void);

static void filecheck(char *name, u8 tag) {
    u8 fd = openfile(name, 1);
    FD = fd;
    COUNT = 2;
    BUF[0] = tag;
    BUF[1] = tag ^ 0x33;
    if (putfd() != 2) error("PAIR WRITE");
    FD = fd;
    if (closefd()) error("PAIR CLOSE");
    mpyield();
    fd = openfile(name, 0);
    if (readbuf(fd) != 2 || BUF[0] != tag || BUF[1] != (tag ^ 0x33))
        error("PAIR READ");
    FD = fd;
    if (closefd()) error("PAIR CLOSE");
}
#endif

/* Sample both ends of each 512-byte span. The block index varies the
 * data even when the parent and child are at the same iteration. */
static void pattern(u8 *p, u16 length, u8 tag, u8 write) {
    u16 last;
    while (length) {
        last = length > 512 ? 511 : length - 1;
        if (write) {
            p[0] = tag;
            p[last] = tag ^ 0x55;
        } else if (p[0] != tag || p[last] != (tag ^ 0x55)) {
            error("PAIR DATA");
        }
        tag += 3;
        p += last + 1;
        length -= last + 1;
    }
}

static int pair(void) {
    u8 stack[197];
    u8 *p;
    u16 length;
    int child;
    u8 tag, turn;

    if (cookie != 0x6d || bss[0] || bss[512] || bss[1030]) error("PAIR INIT");
    /* Leave the trailing metadata inside the 32 KiB arena. */
    length = *args == 's' ? 4098u : 0x8800u - (u16)sbrk(0) - 8;
    if ((length & 511) == 1) --length;
    p = malloc(length);
    if (!p) error("PAIR ALLOC");
    pattern(p, length, 73, 1);
    pattern(stack, sizeof(stack), 26, 1);
    pattern(bss, sizeof(bss), 45, 1);
#if OVTEST
    if (overlay(0)) error("PAIR MAP");
    WINDOW_END = 63;
#endif
    mark(8);
    child = fork();
    mark(child ? 9 : 10);
    if (child < 0) error("PAIR FORK");
    pattern(p, length, 73, 0);
    pattern(stack, sizeof(stack), 26, 0);
    pattern(bss, sizeof(bss), 45, 0);
#if OVTEST
    if (WINDOW_END != 63) error("PAIR CLONE");
    if (!child && overlay(1)) error("PAIR REMAP");
#endif
    for (turn = 0; turn < 4; ++turn) {
        tag = (child ? 0x40 : 0x80) + turn;
        cookie = tag;
        pattern(stack, sizeof(stack), tag + 7, 1);
        pattern(bss, sizeof(bss), tag + 13, 1);
        pattern(p, length, tag, 1);
#if OVTEST
        WINDOW_END = tag;
#endif
        mark(tag);
        mpyield();
#if OVTEST
        if (!turn) filecheck(child ? "/p.dat" : "/c.dat", tag);
        if ((child ? first() : second()) != (child ? 0x35 : 0x71)
            || WINDOW_END != tag) error("PAIR OVERLAY");
#endif
        if (cookie != tag) error("PAIR COOKIE");
        pattern(stack, sizeof(stack), tag + 7, 0);
        pattern(bss, sizeof(bss), tag + 13, 0);
        pattern(p, length, tag, 0);
    }
    if (!child) {
        free(p);
        return 37;
    }
    if (mpwait() != child || FD != 37) error("PAIR WAIT");
    pattern(p, length, tag, 0);
    free(p);
    puts65("PAIR OK");
    flush();
    return 0;
}

/* Keep the stack live across four extra calls. Each local frame fits the
 * cc65 8-bit stack offsets while the combined frames span four pages. */
static int nested(u8 depth) {
    u8 frame[197];
    int status;
    pattern(frame, sizeof(frame), 120 + depth, 1);
    status = depth ? nested(depth - 1) : pair();
    pattern(frame, sizeof(frame), 120 + depth, 0);
    return status;
}

int entry(void) {
    return nested(3);
}
