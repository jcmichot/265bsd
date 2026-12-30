/* Each existing secondary slot owns INDEXSPAN sectors before swap.
 * 0..15 synthetic inode pages; 16..31 paths; 32..138 directories/bmap;
 * 139 config; 140..171 reader; 172..203 suspended caller; 208..335 data. */
#define SIZE32(p) (*(u32 *)(p))
#define U16(p) (*(u16 *)(p))
#define SECTOR ((u8 *)0xba00)
#define INFO ((struct Config *)0xbc00)
#define RECORD ((struct Record *)0xbe00)
#define MAXINO 119
#define BASE3 MBASE[MSLOT]
struct Config {
    u8 kind, slotId, entries;
    u16 target;
    char point[46], spec[160];
    u8 owner[128]; /* virtual sector high byte -> record */
};
struct Record {
    u32 size;
    u8 parent, dir;
    char path[58];
};
static u8 transfer(u8 op, u16 sector, void *buf) {
    return sector < INDEXSPAN && io(op, BASE3 + sector, buf);
}
static u8 record(u8 ino, u8 save) {
    u8 *ptr = SECTOR + ((ino & 7) * 64);
    u16 sector = 16 + (ino >> 3);
    if (ino > MAXINO || !transfer(1, sector, SECTOR))
        return 0;
    if (save) {
        memcpy(ptr, RECORD, 64);
        return transfer(2, sector, SECTOR);
    }
    memcpy(RECORD, ptr, 64);
    return 1;
}
