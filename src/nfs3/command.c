/* /bin/nfs compatibility with the native command and the kernel's @ls and
 * @cat dispatch. The mounted legacy root is distinct from VFS roots. */
#include "sys.h"

static u16 destination;
static u32 position;
static u8 chunk(u8 *data, u16 n) {
    if (destination) {
        if (fs->write(destination, position, data, n) != n)
            return 0;
        position += n;
    } else {
        do {
            emit(*data++);
        } while (--n);
    }
    return 1;
}
static u8 entry(char *name, u8 dir, u32 size) {
    (void)dir;
    (void)size;
    while (*name) {
        emit((*name >= 32 && *name < 127) ? *name : '?');
        name++;
    }
    emit(' ');
    return 1;
}
#define N3_LEGACY
#include "backend.inc"

static u8 getLocal(char *path) {
    char *local = strchr(path, ' '), *leaf;
    if (!local || strncmp(path, "/net/", 5))
        return 0;
    *local++ = 0;
    leaf = strrchr(local, '/');
    leaf = leaf ? leaf + 1 : local;
    if (!*leaf || strlen(leaf) > 14 || strchr(local, ' ') || fs->find(local))
        return 0;
    destination = fs->create(local, 0);
    if (!destination)
        return 0;
    if (!remoteRead(path + 4)) {
        fs->unlink(local, 0);
        return 0;
    }
    text("NFS GET OK\n");
    return 1;
}
u8 client(u8 *api) {
    char *arg = *(char **)(api + 14);
    u8 ok = 0;
    if (!strcmp(arg, "umount")) {
        mountedNFS = 0;
        text("NFS OFF\n");
        return 0;
    }
    if (!slot) {
        text("NFS OFFLINE\n");
        return 1;
    }
    if (*arg == '@' || !strncmp(arg, "get ", 4)) {
        if (mountedNFS && n3Open()) {
            if (*arg != '@')
                ok = getLocal(arg + 4);
            else if (!strncmp(arg, "@ls /net", 8)) {
                ok = remoteList(arg + 8);
                emit(10);
            } else if (!strncmp(arg, "@cat /net", 9))
                ok = remoteRead(arg + 9);
        }
    } else {
        mountedNFS = ok = remoteStart(arg);
        if (ok)
            text("NFS /net RO\n");
    }
    remoteStop();
    if (!ok)
        text("NFS ERROR\n");
    return !ok;
}
