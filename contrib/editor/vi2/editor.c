/* 2.65BSD vi, adapted from x80/vi.c on the GNU nano WIP2 paging engine.
 * GPL-2.0-or-later, see COPYING. */
/* Logical byte offsets, including the point and the mark, are 24-bit.
 * The two spans occupy [0,gap) and [gap+(Position)CAPACITY-length,CAPACITY).
 * Only offsets inside a frame and bounded transfers use 16-bit integers. */
#include "bridge.h"
typedef unsigned char u8;
typedef unsigned short u16;
#include "../x80/fastalloc.h"
extern void service(void);
typedef unsigned _BitInt(24) Position;
#define BLOCK __attribute__((section(".blocks"), noinline))
#define EX __attribute__((section(".commands"), noinline))
#define RE __attribute__((section(".regex"), noinline))
extern char blkSize, exSize, reSize;
static u8 module(u8 id);
#define MISS 255
#define LINES 22
#define ROWLEN 80
#define SLOTS 2
#define NONE 65535u
static Position length, gap, top;
/* Exclusive X80 scratch, also used by as and ld outside this command.
 * Directory entries are biased by one. Zero denotes an unused sector. */
#define backing ((u16 *)0x0a00)
static u16 ids[SLOTS], allocated;
static u8 dirty, pending[SLOTS];
static char *frames[SLOTS], *active;
static Position clipped;

static u16 activeId;
static const char *status;
static Position start, end;
static u8 redraw, valid, refresh;
static Position point, mark;
/* One undo record. A deletion keeps its bytes in the unnamed register. */
static Position undoAt, undoLen;
static u8 undoCode, oldByte;
#define filename ((const char *)BOX->name)
#define MESSAGE 23

static u8 call(u8 op) {
    if (BOX->error)
        return 0;
    BOX->op = op;
    service();
    return BOX->result;
}
static u8 key(void) {
    call(KEY);
    return BOX->key;
}
static u8 transfer(u8 op, Position offset, char *p, u16 n) {
    BOX->address = (u16)p;
    BOX->offset = offset;
    BOX->count = n;
    return call(op);
}
/* Dense backing numbers let the faralloc interface grow in write order
 * even when a newly typed prefix occupies a low physical page. */
static char *frame(u16 id, u8 writing) {
    u8 i;
    u16 prev;
    /* The other frame is the only possible victim while copying. */
    i = ids[0] == id ? 0 : 1;
    if (ids[i] != id) {
        i = (activeId == ids[0]);
        prev = ids[i];
        BOX->address = (u16)frames[i];
        if (pending[i]) {
            if (!backing[prev])
                backing[prev] = ++allocated;
            BOX->page = backing[prev] - 1;
            call(SPILL);
        }
        if (backing[id]) {
            BOX->page = backing[id] - 1;
            call(FETCH);
        }
        ids[i] = id;
        pending[i] = 0;
    }
    if (writing)
        pending[i] = 1;
    activeId = id;
    active = frames[i];
    return active;
}
static Position physical(Position pos) {
    return pos < gap ? pos : pos + (Position)CAPACITY - length;
}
static char get(Position pos) {
    Position a = physical(pos);
    if ((a >> 9) != activeId)
        frame(a >> 9, 0);
    return active[a & 511];
}
static void put(Position pos, char value) {
    Position a = physical(pos);
    frame(a >> 9, 1)[a & 511] = value;
}
/* A whole page travels by exchanging directory entries, even if dirty.
 * For a fragment the next frame() call keeps the source pinned. */
static void relocate(u16 from, u16 to) {
    u8 i;
    u16 t = backing[from];
    backing[from] = backing[to];
    backing[to] = t;
    for (i = 0; i < SLOTS; i++) {
        if (ids[i] == from)
            ids[i] = to;
        else if (ids[i] == to)
            ids[i] = from;
    }
    activeId = NONE;
    BOX->swaps++;
}
static void fragment(u16 src, u16 off, u16 dst, u16 at, u16 n) {
    char *s = frame(src, 0) + off;
    char *d = frame(dst, 1) + at;
    __builtin_memcpy(d, s, n);
}
static void move(Position dest) {
    while (gap != dest && !BOX->error) {
        Position a, b, n;
        u16 bound;
        if (gap < dest) {
            a = gap + (Position)CAPACITY - length;
            b = gap;
            n = dest - gap;
            bound = 512 - (a & 511);
            if (n > bound)
                n = bound;
            bound = 512 - (b & 511);
            if (n > bound)
                n = bound;
            gap += n;
        } else {
            a = gap;
            b = gap + (Position)CAPACITY - length;
            n = gap - dest;
            bound = ((a - 1) & 511) + 1;
            if (n > bound)
                n = bound;
            bound = ((b - 1) & 511) + 1;
            if (n > bound)
                n = bound;
            gap -= n;
            a -= n;
            b -= n;
        }
        if (n == 512)
            relocate(a >> 9, b >> 9);
        else
            fragment(a >> 9, a & 511, b >> 9, b & 511, n);
    }
}
static Position bol(Position p) {
    while (p && get(p - 1) != 10)
        --p;
    return p;
}
static Position eol(Position p) {
    while (p < length && get(p) != 10)
        ++p;
    return p;
}
static void focus(void) {
    if (valid && point >= start && point <= end)
        return;
    start = bol(point);
    end = eol(point);
    valid = 1;
}
static void changed(void) { dirty = refresh = 1; }
static void insert(const char *s, u16 n) {
    if (!n)
        return;
    if (n > (Position)MAXTEXT - length) {
        status = "Buffer full";
        return;
    }
    move(point);
    if (n == 1 && *s != 10 && valid && point >= start && point <= end)
        end++;
    else {
        valid = 0;
        redraw = 1;
    }
    while (n--) {
        frame(gap >> 9, 1)[gap & 511] = *s++;
        ++gap;
        ++length;
    }
    point = gap;
    changed();
}
static void removeText(Position pos, Position n) {
    if (!n || pos > length || n > length - pos)
        return;
    move(pos);
    length -= n;
    point = pos;
    valid = 0;
    redraw = 1;
    changed();
}
/* Clipboard shares the faralloc pool, but never aliases text pages. */
static BLOCK void regionTransfer(Position p, Position left, u8 paste, Position k) {
    while (left && !BOX->error) {
        Position a = paste ? p : physical(p);
        u16 n = 512 - (a & 511), room = 512 - (k & 511);
        if (n > room)
            n = room;
        if (!paste && p < gap && gap - p < n)
            n = gap - p;
        if (left < n)
            n = left;
        /* Without RAMWorks the 240-byte bank table is unused. Store the
         * prefix here, even when a later cut appends more than 240 bytes. */
        if (BOX->banks <= 1 && k < 240) {
            char *clip = (char *)0x0f02 + (u8)k;
            char *text = frame(a >> 9, paste) + (a & 511);
            if (n > 240 - k)
                n = 240 - k;
            if (paste)
                __builtin_memcpy(text, clip, n);
            else
                __builtin_memcpy(clip, text, n);
        } else if (paste)
            fragment(TEXT_PAGES + (k >> 9), k & 511, a >> 9, a & 511, n);
        else
            fragment(a >> 9, a & 511, TEXT_PAGES + (k >> 9), k & 511, n);
        left -= n;
        p += n;
        k += n;
    }
}
static void blank(void) {
    u8 i = 0;
    do
        ROW[i++] = 160;
    while (i < 80);
}
static void show(u8 y) {
    BOX->page = y;
    call(SHOW);
}
/* Enhanced //e alternates use codes $60..$7F for inverse lowercase. */
static u8 inverse(u8 c) { return c >= 64 && c < 96 ? c - 64 : c; }
static void label(u8 y, const char *s, u8 reverse) {
    u8 i = 0;
    blank();
    while (*s && i < 80) {
        u8 c = *s++;
        ROW[i++] = reverse ? inverse(c) : (c | 128);
    }
    show(y);
}
#include "screen.inc"
static char pattern[48];
#define replacement ((char *)0x8020)
static u8 plen;
static EX u8 prompt(const char *title, char *s) {
    u8 c, n = 0;
    label(MESSAGE, title, 0);
    for (;;) {
        c = key();
        if (c == 3 || c == 7 || c == 27) {
            status = "Cancelled";
            s[0] = 0;
            return MISS;
        }
        if (c == 13 || c == 10)
            break;
        if (c == 8 || c == 127) {
            if (n)
                n--;
        } else if (c >= 32 && c < 127 && n < (s == pattern ? 47 : 95))
            s[n++] = c;
        s[n] = 0;
        label(MESSAGE, s, 0);
    }
    s[n] = 0;
    return n;
}
static EX void save(void) {
    Position pos = 0, n, a;

    /* Combine both spans into one V7 write for a one-sector document. */
    if (length <= 512)
        move(length);
    if (!call(CREATE)) {
        status = "Save failed";
        return;
    }
    while (pos < length) {
        char *data;
        a = physical(pos);
        u16 room = 512 - (a & 511);
        n = (pos < gap ? gap : length) - pos;
        data = frame(a >> 9, 0) + (a & 511);
        /* frame() pins the last sector. If the next sector is adjacent
         * in MAIN, commit both with one V7 inode/size update. */
        if (n > room) {
            if (frame((a >> 9) + 1, 0) == data + room) {
                room += 512;
                BOX->pairs++;
            }
            if (n > room)
                n = room;
        }
        if (BOX->error || !transfer(WRITE, pos, data, n))
            goto fail;
        pos += n;
    }
    if (!call(COMMIT))
        goto fail;
    dirty = 0;
    status = "Saved";
    return;
fail:
    call(ABORT);
    status = "Write error";
}
/* Read directly into unused space. Publish offsets only after the last
 * successful read. Embedded NUL is data and renders as a blank. */
static __attribute__((section(".init"))) u8 load(Position dest, Position size) {
    Position pos = 0;
    while (pos < size) {
        u16 n = 512 - (dest & 511);
        if (n > size - pos)
            n = size - pos;
        if (!transfer(READ, pos, frame(dest >> 9, 1) + (dest & 511), n))
            return 0;
        pos += n;
        dest += n;
    }
    return 1;
}
static u8 cached;
static u8 module(u8 id) {
    if (cached == id)
        return 1;
    cached = 0;
    BOX->address = (u16)(id == 1 ? "/lib/viblock" : id == 2 ? "/lib/viex" : "/lib/vire");
    BOX->count = id == 1 ? (u16)&blkSize : id == 2 ? (u16)&exSize : (u16)&reSize;
    if (!call(MODULE)) {
        status = "Module error";
        return 0;
    }
    cached = id;
    return 1;
}
#include "vi.inc"

static __attribute__((section(".init"))) void init(void) {
    u16 i;
    fastinit();
    for (i = 0; i < SLOTS; i++) {
        frames[i] = fastalloc(512);
        if (!frames[i]) {
            BOX->error = 1;
            return;
        }
        ids[i] = NONE;
    }
    BOX->slots = SLOTS;
    activeId = NONE;
    for (i = 0; i < TEXT_PAGES + CLIP_PAGES; i++)
        backing[i] = 0;
    length = BOX->size;
    if (!load(CAPACITY - length, length)) {
        BOX->error = 1;
        return;
    }
    redraw = 1;
    status = filename;
}
__attribute__((section(".first"), used)) void engine(void) {
    init();
    /* The enhanced //e decodes inverse lowercase as flashing punctuation
     * unless ALTCHARSET is enabled. Preserve the caller's display mode. */
    u8 previousCharset = *(volatile u8 *)0xc01e;
    *(volatile u8 *)0xc00f = 0;
    while (!BOX->error) {
        display();
        if (BOX->error || !command(key()))
            break;
    }
    if (!(previousCharset & 0x80))
        *(volatile u8 *)0xc00e = 0;
}
