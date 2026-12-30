#define PASCAL_X80
/* Private x80 Pascal array runtime. The linker patches image_end with
 * the first free address after PCC code, user data and libc. */
#include "lib.h"
#include <string.h>
#include <setjmp.h>
Xapi *os;
extern unsigned image_end;
extern int body(void);
static jmp_buf abort_array;
static void fault(const char *msg)
{
    outs("Pascal: ");
    outs(msg);
    putchar(10);
    longjmp(abort_array, 1);
}
#define PAGE_ERROR fault
#include "fastalloc.h"
#include "faralloc.h"

static Store65 arena;
static u8 frames[128];
static int *local;
/* Pin the page buffer above local storage. Indexed 65C02 copies then
 * have the same alignment regardless of the linked program size. */
static int *cache = (int *)0xbe00u;
static int *spare;
static int previous_page = -1;
static u8 previous_dirty;
static unsigned capacity, used;
static int heapfloor = 32767;
static int current = -1;
static u8 dirty;
int value;

/* Array handles are word offsets. Index validation precedes flattening. */
int checkword(unsigned offset)
{
    if (offset >= (unsigned)value)
        fault("array index");
    return offset;
}
int pnew(unsigned length)
{
    unsigned base = used;
    if (!length)
#ifdef NUMERIC
        return used; /* A VAR-only routine may have an empty frame. */
#else
        return 0;
#endif
    if (length > heapfloor - used)
        fault("array space");
    used += length;
    return base;
}
int pmark(void) { return used; }
int pdrop(unsigned mark)
{
    if (mark > used)
        fault("array frame");
    used = mark;
    return 0;
}

/* The X80 loader clears BSS. A zero directory entry denotes a hole.
 * Store physical page numbers plus one, including 128 for the last page.
 * faralloc still sees a dense sequence even when NEW starts at the top. */
static u8 backing[128];

static void replace_page(u8 page)
{
    u8 slot;
    /* The second entry holds the last page, often the loop counters
     * directly after a large array. Exchange pointers, never page data. */
    if (spare) {
        int *old = cache;
        int old_page = current;
        u8 old_dirty = dirty;
        cache = spare;
        current = previous_page;
        dirty = previous_dirty;
        spare = old;
        previous_page = old_page;
        previous_dirty = old_dirty;
        if (page == current)
            return;
    }
    if (dirty) {
        slot = backing[current];
        if (!slot) {
            slot = arena.pages + 1;
            backing[current] = slot;
        }
        page65(&arena, 2, slot - 1, cache);
        dirty = 0;
    }
    slot = backing[page];
    if (slot)
        page65(&arena, 1, slot - 1, cache);
    else
        memset(cache, 0, 512);
    current = page;
}

/* The final dirty page is disposable on program exit. */
static int *address(unsigned index)
{
    unsigned page;
    if (index >= 32767u || (index >= used && index < heapfloor))
        fault("array address");
    if (index < capacity)
        return local + index;
    index -= capacity;
    page = index >> 8;
    if (page != current)
        replace_page(page);
    return cache + (index & 255);
}
int pload(unsigned index) { return *address(index); }
int storeword(unsigned index)
{
    int *p = address(index);
    *p = value;
    if (index >= capacity)
        dirty = 1;
    return value;
}
int runpas(Xapi *api)
{
    int result;
    unsigned ceiling;
    os = api;
    fastinit();
    farinit(1);
    faropen(&arena, "/tmp/.parray", frames, 128);
    if (setjmp(abort_array))
        result = 2;
    else {
        /* Reserve the part of the window occupied by the native linker. */
        if (image_end < fastmark() || image_end > 0xc000u)
            fault("image end");
        if (image_end > fastmark())
            fastalloc(image_end - fastmark());
        if (fastmark() > 0xbe00u)
            fault("array cache");
        /* Preserve at least 1 KiB of near storage in two-page mode.
         * Tight images retain the single-page configuration. */
        ceiling = fastmark() <= 0xb800u ? 0xbc00u : 0xbe00u;
        capacity = (ceiling - fastmark()) / 2;
        local = fastalloc(capacity * 2);
        if (fastmark() < ceiling)
            fastalloc(1);
        if (ceiling == 0xbc00u)
            spare = fastalloc(512);
        if (fastalloc(512) != cache)
            fault("array cache");
        result = body();
    }
#ifdef ARRAY_TRACE
    outs("ARRAY near ");
    os->decimal(capacity);
    outs(" aux ");
    os->decimal(arena.ram);
    outs(" v7 ");
    os->decimal(arena.pages - arena.ram);
    putchar(10);
#endif
    close65(&arena);
    return result;
}
#ifdef NUMERIC
#include "numrt.h"
#ifdef EXTNUM
#include "extended.h"
#endif
#else
#include "heap.h"
#ifdef TEXTIO
#include "textio.h"
int binput(int n) { return binaryput(n, value); }
int rawput(int n) { return byteput(n, value); }
int putint(int n) { return printint(n, value); }
int putchr(int n) { return printchar(n, value); }
#endif
#include "ops.h"
#ifdef KEYLIB
/* Scalar floating input needs only an echoed character, with CR mapped to LF. */
int z95(int unused)
{
    int c;
    (void)unused;
    os->refresh();
    c = os->getkey();
    if (c == 13)
        c = 10;
    putchar(c);
    return c;
}
#endif
#endif
