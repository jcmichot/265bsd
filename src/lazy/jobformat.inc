/* V7-like long form for a read-only mount. A dash denotes an unknown
 * timestamp. Do not invent a local owner for a remote account. */
static u8 flags;
#define HUMAN (flags&8)
#define EMIT(s) text(s)
#include "hsize.inc"
#include "stamp.inc"
static void showEntry(char *name, u8 dir, u32 size) {

    if (*name=='.' && !(flags&1)){modified=0;return;}
    if (flags&2) {
        text(dir?"dr-xr-xr-x  2 ":"-r--r--r--  1 ");
        text("     - ");
        displaySize(size,10);
        showDate();
    }
    text(name);
    if ((flags&4) && dir) text("/");
    text("\n");
}
