/* Called on a cache miss with the suspended X80 window on the disk.
 * Never call V7 from here. Use only root sector I/O and network routines. */
#include "sys.h"
#include "layout.h"
#define FETCH_ONLY
#define N3_READ_ONLY
#define WANTED U16(0x68f0)
#define BUFFER ((u8 *)0xba00)
static u16 nextPage, used;
static u8 chunk(u8 *data, u16 n) {
    u16 k;
    while (n) {
        if (!used && n >= 512) {
            if (!transfer(2, nextPage++, data))
                return 0;
            k = 512;
        } else {
            k = 512 - used;
            if (k > n)
                k = n;
            memcpy(BUFFER + used, data, k);
            used += k;
            if (used == 512) {
                if (!transfer(2, nextPage++, BUFFER))
                    return 0;
                used = 0;
            }
        }
        n -= k;
        data += k;
    }
    return 1;
}
#ifdef SMB
#include "smb.inc"
#else
#include "backend.inc"
#endif
u8 client(void) {
    u8 id, ok, band = WANTED >> 8;
    u32 start = (WANTED & 128) ? 65536UL : 0;
    u32 amount;
    if (!transfer(1, 139, INFO) || band >= 128)
        return 0;
    id = INFO->owner[band];
    while (band > 8 && INFO->owner[band - 1] == id) {
        start += 131072UL;
        band--;
    }
    if (id < 3 || id > INFO->entries || !record(id, 0) || RECORD->dir || RECORD->size <= start)
        return 0;
    amount = RECORD->size - start;
    if (amount > 65536UL)
        amount = 65536UL;
    nextPage = 208;
    used = 0;
    ok = remoteStart(INFO->spec) && remoteReadRange(RECORD->path, start, amount);
    remoteStop();
    if (ok && used) {
        memset(BUFFER + used, 0, 512 - used);
        ok = transfer(2, nextPage, BUFFER);
    }
    return ok;
}
