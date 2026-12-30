/* Materialize V7 metadata only. High bytes >= 8 encode a remote file,
 * low bytes are sector positions. The kernel fetches data on demand. */
#define BSD65_SOURCE_TREE
#include "../x80/abi.h"
#include "layout.h"
#define NODEPAGE ((u8 *)0xb000)
#define PAGE ((u8 *)0xb200)
#define DOUBLE ((u8 *)0xb400)
static u16 next;
static u8 band = 8;
static u8 *node;
static u8 putPage(u8 *page) { return next <= 1132 && transfer(2, (next++) - 994, page); }
static void sizeNode(u32 bytes) {
    U16(node + 8) = bytes >> 16;
    U16(node + 10) = bytes;
}
static u8 fileNode(u8 id, u32 length) {
    u16 i, j, base = (u16)band << 8, n = (length + 511) >> 9;
    u16 pages = (n + 255) >> 8, table = 0;
    if (length > 6291456UL || band + pages > 128)
        return 0;
    while (pages--)
        INFO->owner[band++] = id;
    U16(node) = 0100444;
    U16(node + 2) = 1;
    sizeNode(length);
    for (i = 0; i < n && i < 10; i++)
        U16(node + 13 + 3 * i) = base + i;
    if (n > 10) {
        U16(node + 43) = next;
        memset(PAGE, 0, 512);
        for (j = 0; i < n && j < 128; j++, i++)
            U16(PAGE + 2 + 4 * j) = base + i;
        if (!putPage(PAGE))
            return 0;
    }
    if (n > 138) {
        memset(DOUBLE, 0, 512);
        U16(node + 46) = next;
        /* Double-indirect table followed by consecutive pointer pages. */
        for (j = 138; j < n; j += 128) {
            U16(DOUBLE + 2 + 4 * table) = next + 1 + table;
            table++;
        }
        if (!putPage(DOUBLE))
            return 0;
        while (i < n) {
            memset(PAGE, 0, 512);
            for (j = 0; j < 128 && i < n; j++, i++)
                U16(PAGE + 2 + 4 * j) = base + i;
            if (!putPage(PAGE))
                return 0;
        }
    }
    return 1;
}
static u8 directory(u8 id, u8 parent) {
    u8 j, at = 2;
    char *name;
    u8 *e;
    U16(node) = 040555;
    U16(node + 2) = 2;
    memset(PAGE, 0, 512);
    U16(PAGE) = id;
    PAGE[2] = '.';
    U16(PAGE + 16) = parent;
    PAGE[18] = PAGE[19] = '.';
    for (j = 3; j <= INFO->entries; j++) {
        if (!record(j, 0))
            return 0;
        if (RECORD->parent != id)
            continue;
        if (!(at & 31)) {
            U16(node + 13 + 3 * ((at - 1) >> 5)) = next;
            if (!putPage(PAGE))
                return 0;
            memset(PAGE, 0, 512);
        }
        name = strrchr(RECORD->path, '/');
        name = name ? name + 1 : RECORD->path;
        if (strlen(name) > 14)
            return 0;
        e = PAGE + 16 * (at & 31);
        U16(e) = j;
        memcpy(e + 2, name, strlen(name));
        at++;
    }
    sizeNode((u16)at * 16);
    U16(node + 13 + 3 * ((at - 1) >> 5)) = next;
    return putPage(PAGE);
}
static u8 build(void) {
    u8 i;
    next = 1026;
    memset(NODEPAGE, 0, 512);
    for (i = 2; i <= INFO->entries; i++) {
        if (!record(i, 0))
            return 0;
        node = NODEPAGE + 64 * ((i - 1) & 7);
        if (RECORD->dir) {
            if (!directory(i, RECORD->parent))
                return 0;
        } else if (!fileNode(i, RECORD->size))
            return 0;
        if (!(i & 7) || i == INFO->entries) {
            if (!transfer(2, (i - 1) >> 3, NODEPAGE))
                return 0;
            memset(NODEPAGE, 0, 512);
        }
    }
    return 1;
}
static u8 stage(void) {
    u16 code = fs->find(INFO->kind == 5 ? "/lib/smbread" : "/lib/nfsread");
    u16 j;
    if (!code || code >= 8192 || fs->size(code) != 16384UL)
        return 0;
    for (j = 0; j < 32; j++) {
        if (fs->read(code, (u32)j * 512, PAGE, 512) != 512 || !transfer(2, 140 + j, PAGE))
            return 0;
    }
    return 1;
}
u8 client(Xapi *os) {
    u8 i = *os->arguments - 'A';
    u16 sector;
    if (i >= 16 || MROOT[i] || MBASE[i] != *os->swapBase - INDEXSTART + INDEXSPAN * i)
        goto fail;
    MSLOT = i;
    if (!transfer(1, 139, INFO) || INFO->slotId != i || (INFO->kind != 5 && INFO->kind != 6) ||
        INFO->entries > MAXINO || INFO->entries < 2 || INFO->target <= 2 || INFO->target > 8192 ||
        fs->find(INFO->point) != INFO->target)
        goto fail;
    if (!stage() || !build() || !transfer(2, 139, INFO))
        goto fail;
    sector = *os->swapBase - 191 + (i >> 3);
    if (!io(1, sector, PAGE))
        goto fail;
    strcpy((char *)PAGE + 64 * (i & 7), INFO->point);
    if (!io(2, sector, PAGE))
        goto fail;
    REG(0x68e0 + i) = 0;
    MDRIVE[i] = 32 + i;
    MKIND[i] = INFO->kind;
    MEND[i] = (u16)band << 8;
    MROOT[i] = INFO->target;
    text(INFO->point);
    text(" mounted ro\n");
    return 0;
fail:
    text("mount: V7 index error\n");
    return 1;
}
