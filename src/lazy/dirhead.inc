/* Each record occupies 16 bytes, as on disk. A continuation has an
 * otherwise impossible local inode. Only the last fragment ends a name.
 * Keep fragments contiguous even when they straddle a sector. */
#define RECORD_PAGE ((u8*)0x6900)
static u16 used;
static u8 flags;
static u8 appendName(char *name, u8 dir, u32 size) {
    u16 left=strlen(name);
    while (left) {
        u8 *dest=RECORD_PAGE+(used&511);
        if (used>=65504u) return 0;
        U16(dest)=left>14?65535u:65534u;
        memset(dest+2,0,14);
        memcpy(dest+2,name,left>14?14:left);
        used+=16;
        if (!(used&511) && !transfer(2,207+(used>>9),RECORD_PAGE)) return 0;
        if (left<=14) break;
        left-=14;
        name+=14;
    }
    return 1;
}
