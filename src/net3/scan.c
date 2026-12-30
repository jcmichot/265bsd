/* Breadth-first traversal. The pending directory queue is on disk, never
 * recursive on the 65C02 stack. Publish the mount only after indexing. */
#define BSD65_SOURCE_TREE
#include "../x80/abi.h"
#include "layout.h"
static u8 parentId, lastId, tooBig;
static char prefix[58];
static u8 entry(char *name, u8 dir, u32 size) {
    u16 k, n = strlen(name), m = strlen(prefix);
    for (k = 0; k < n; k++) {
        if (name[k] < 32 || name[k] > 126) {
            tooBig = 1;
            return 0;
        }
    }
    if (!n || n > 14 || m + n + (m != 0) > 57 || lastId >= MAXINO || (!dir && size > 6291456UL) ||
        strpbrk(name, "/\\:*?")) {
        tooBig = 1;
        return 0;
    }
    memset(RECORD, 0, 64);
    RECORD->parent = parentId;
    RECORD->dir = dir;
    RECORD->size = dir ? 0 : size;
    strcpy(RECORD->path, prefix);
    if (m)
        strcat(RECORD->path, "/");
    strcat(RECORD->path, name);
    return record(++lastId, 1);
}
#ifdef SMB
#include "smb.inc"
#define KIND 5
#else
#define N3_LIST_ONLY
#include "backend.inc"
#define KIND 6
/* Keep one canonical "host port /export" for the scan and later cache
 * misses. Accept host:/export, host:port:/export and host:port/export.
 * The backend validates the IPv4 address and the nonzero 16-bit port. */
static u8 nfsSpec(char *source) {
    char *port = strchr(source, ':'), *path;
    u16 len = strlen(source);
    if (!port || port == source)
        return 0;
    *port++ = ' ';
    path = strchr(port, '/');
    if (!path)
        return 0;
    if (path == port) {
        if (len + 6 >= sizeof INFO->spec)
            return 0;
        *path = 0;
        strcpy(INFO->spec, source);
        strcat(INFO->spec, "20048 /");
        strcat(INFO->spec, path + 1);
    } else {
        if (path[-1] == ':') {
            path[-1] = ' ';
        } else {
            if (len + 1 >= sizeof INFO->spec)
                return 0;
            /* The mount point has already been saved in INFO->point. */
            memmove(path + 1, path, strlen(path) + 1);
            *path = ' ';
        }
        strcpy(INFO->spec, source);
    }
    return 1;
}
#endif
static u8 scan(void) {
    memset(RECORD, 0, 64);
    RECORD->parent = 2;
    RECORD->dir = 1;
    lastId = 2;
    if (!record(2, 1))
        return 0;
    for (parentId = 2; parentId <= lastId; parentId++) {
        if (!record(parentId, 0))
            return 0;
        if (!RECORD->dir)
            continue;
        strcpy(prefix, RECORD->path);
        if (!remoteList(prefix))
            return 0;
    }
    INFO->entries = lastId;
    return transfer(2, 139, INFO);
}
u8 client(Xapi *os) {
    char *arg = os->arguments, *point;
    u8 i, ok;
    u16 target;
    if (!strncmp(arg, "-o ro ", 6))
        arg += 6;
#ifdef SMB
    if (!strncmp(arg, "-o ro,guest ", 12))
        arg += 12;
    if (!strncmp(arg, "-o guest ", 9))
        arg += 9;
#endif
    point = strchr(arg, ' ');
    if (!point || *arg == '-' || strlen(arg) >= 160 || os->busy())
        goto bad;
    *point++ = 0;
    if (!strcmp(point, "/net"))
        goto bad;
    if (*point != '/' || strlen(point) > 45 || strchr(point, ' '))
        goto bad;
    target = fs->find(point);
    if (target <= 2 || target > 8192 || target == 12 || target == 19 || target == U16(0x2b0) ||
        target == cwd || !(fs->mode(target) & DIR))
        goto bad;
    /* A spelling such as /./bin or /lib/ must not hide the mount tools
     * or the readers needed by the next mount. */
    if (target == fs->find("/bin") || target == fs->find("/lib"))
        goto bad;
    for (i = 0; i < 16 && MROOT[i]; i++)
        ;
    if (i == 16)
        goto bad;
    memset(INFO, 0, 512);
    INFO->kind = KIND;
    INFO->target = target;
    INFO->slotId = i;
    strcpy(INFO->point, point);
#ifdef SMB
    /* SMB's session setup splits the input in place. Keep the saved UNC. */
    strcpy(INFO->spec, arg);
#else
    if (!nfsSpec(arg))
        goto bad;
    arg = INFO->spec;
#endif
    MSLOT = i;
    MBASE[i] = *os->swapBase - INDEXSTART + INDEXSPAN * i;
    ok = remoteStart(arg) && scan();
    remoteStop();
    if (!ok) {
        MBASE[i] = 0;
#ifdef MOUNT_DIAGNOSTICS
        if (tooBig) {
            text("mount: V7 name, size or index limit");
        } else {
#ifdef SMB
            text("mount: SMB2 TCP 445 ");
            if (!dialect)
                text("connection or negotiation failed");
            else if (commandId == 1)
                text("guest session failed");
            else if (commandId == 3)
                text("share connection failed");
            else
                text("directory index failed");
            if (status && status != 0xc0000016UL) {
                u8 digit;
                text(" status 0x");
                for (digit = 0; digit < 8; digit++) {
                    emit("0123456789ABCDEF"[status >> 28]);
                    status <<= 4;
                }
            }
#else
            text("mount: NFS ");
            if (!mountPort) {
                text("check address, path and UDP socket");
            } else {
                text(N3_TX[15] == 0xa5 ? "MOUNT" :
                     N3_TX[23] == 16 ? "READDIR" :
                     N3_TX[23] == 3 ? "LOOKUP" : "GETATTR");
                text(" UDP ");number(mountPort);text(": ");text(mountIssue);
                if (mountStatus) {
                    text(" status ");number(mountStatus);
                }
            }
#endif
        }
        emit(10);
#else
        text(tooBig ? "mount: V7 size or name limit\n" : "mount: remote index failed\n");
#endif
        return 1;
    }
    /* The small index builder shares neither stack nor code with the client. */
    REG(0x7100) = 'A' + i;
    REG(0x7101) = 0;
    strcpy((char *)0x71a0, "/bin/netindex");
    os->arguments = (char *)0x7100;
    os->command = (char *)0x71a0;
    os->monitor->m->refresh = 7;
    return 0;
bad:
    text("mount: invalid or busy point, read-only only\n");
    return 1;
}
