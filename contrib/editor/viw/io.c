/* 2.65BSD X80 API glue. Only these entry points use the system cc65 ABI. */
#define BSD65_SOURCE_TREE
#include "../x80/abi.h"
#include "bridge.h"
static Xapi *os;
#define vol (*os->volume)
#define PAGE_ERROR(reason)                                                                   \
    do {                                                                                     \
        BOX->error = 1;                                                                      \
        return;                                                                              \
    } while (0)
#include "../x80/faralloc.h"
static Store65 store;
#define frames ((u8 *)0x0f02)
static u16 source, tmp, input;
static char *filename, *stage;
static u8 original[64], replacement[64];
extern void __fastcall__ showRow(u8 row);
extern void emptyRow(void);
extern void run(void);

static void cancel(void) {
    if (tmp)
        vol->unlink(stage, 0);
    tmp = 0;
}
/* As in vi, switch the V7 block lists only after writing the entire text.
 * Keep both inodes allocated if the second metadata update fails. */
static u8 commit(void) {
    u8 i, t;
    if (!tmp || !os->getinode(tmp, replacement, 0))
        return 0;
    for (i = 8; i < 51; i++) {
        t = original[i];
        original[i] = replacement[i];
        replacement[i] = t;
    }
    if (!os->getinode(source, original, 1))
        return 0;
    if (!os->getinode(tmp, replacement, 1)) {
        tmp = 0;
        BOX->error = 1;
        return 0;
    }
    cancel();
    return 1;
}
void service(void) {
    char *ptr = (char *)BOX->address;
    u16 count = BOX->count;
    BOX->result = 1;
    switch (BOX->op) {
    case KEY:
        BOX->key = os->getkey();
        break;
    case SHOW:
        showRow(BOX->page);
        break;
    case OPEN_INSERT:
        input = vol->find(ptr);
        if (!input || input > 8192 || (vol->mode(input) & DIR))
            BOX->result = 0;
        else
            BOX->size = vol->size(input);
        break;
    case READ:
        if (vol->read(input, BOX->offset, ptr, count) != count)
            BOX->result = 0;
        break;
    case SPILL:
    case FETCH:
        page65(&store, BOX->op == SPILL ? 2 : 1, BOX->page, ptr);
        if (BOX->op == SPILL)
            BOX->writes++;
        else
            BOX->reads++;
        BOX->ram = store.ram;
        BOX->disk = store.pages - store.ram;
        break;
    case CREATE:
        if (!source || (char *)BOX->name != filename) {
            if (vol->find((char *)BOX->name) || !strcmp((char *)BOX->name, "/.vi-page")) {
                BOX->result = 0;
                break;
            }
            stage = (char *)BOX->name;
            tmp = vol->create(stage, 0);
        } else {
            if (vol->find(filename) != source || !(vol->mode(source) & 0200) ||
                !os->getinode(source, original, 0)) {
                BOX->result = 0;
                break;
            }
            stage = original[51] == 2 ? "/ram/.vi-save"
                    : original[51]    ? "/tmp/.vi-save"
                                      : "/.vi-save";
            tmp = vol->find(stage) ? 0 : vol->create(stage, 0);
        }
        BOX->result = tmp != 0;
        break;
    case WRITE:
        BOX->result = vol->write(tmp, BOX->offset, ptr, count) == count;
        break;
    case ABORT:
        cancel();
        break;
    case COMMIT:
        if (stage != (char *)BOX->name)
            BOX->result = commit();
        else {
            source = tmp;
            tmp = 0;
            filename = stage;
        }
        break;
    }
}
u8 entry(Xapi *api) {
    u8 i;
    os = api;
    filename = os->arguments;
    memset((void *)BOX, 0, sizeof(Request));
    if (strlen(filename) > 47 || !strcmp(filename, "/.vi-page") || *(u8 *)0xe063 != 80 ||
        *(u8 *)0xe064 != 24) {
        os->print("vi: arg\n");
        return 1;
    }
    source = *filename ? vol->find(filename) : 0;
    if (source &&
        (source > 8192 || (vol->mode(source) & DIR) || vol->size(source) > MAXTEXT)) {
        os->print("V7 max 256K\n");
        return 1;
    }
    input = source;
    BOX->name = (u16)filename;
    BOX->size = source ? vol->size(source) : 0;
    BOX->banks = *os->banks;
    farinit(1);
    faropen(&store, "/.vi-page", frames, TEXT_PAGES + CLIP_PAGES);
    tmp = 0;
    run();
    close65(&store);
    cancel();
    emptyRow();
    for (i = 0; i < 24; i++)
        showRow(i);
    *os->cursor = 0;
    os->print(BOX->error ? "VI ERROR\n" : "VI EXIT\n");
    return BOX->error != 0;
}
