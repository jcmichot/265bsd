/* V7-like long form for a read-only mount. A dash denotes an unknown
 * timestamp. Do not invent a local owner for a remote account. */
static u8 flags;
static void showEntry(char *name, u8 dir, u32 size) {
    char buf[12];
    u8 width=9;
    if (*name=='.' && !(flags&1)) return;
    if (flags&2) {
        text(dir?"dr-xr-xr-x  2 ":"-r--r--r--  1 ");
        text("     - ");
        buf[10]=0;
        do {
            buf[width--]='0'+(u8)(size%10);
            size/=10;
        } while (size);
        while (width<10) buf[width--]=' ';
        text(buf);
        text("                - ");
    }
    text(name);
    if ((flags&4) && dir) text("/");
    text("\n");
}
