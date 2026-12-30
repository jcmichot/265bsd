/* Standalone WIP2 syntax plus a direct download to a new V7 file. */
#include "sys.h"
static u16 destination;
static u32 position;
static u8 chunk(u8 *data, u16 n) {
    if (destination) {
        if (fs->write(destination, position, data, n) != n)
            return 0;
        position += n;
    } else
        while (n--)
            emit(*data++);
    return 1;
}
static u8 entry(char *name, u8 dir, u32 size) {
    (void)dir;
    (void)size;
    text(name);
    emit(10);
    return 1;
}
#define SMB_COMMAND
#include "smb.inc"
static char *field(char *p) {
    while (*p && *p != ' ')
        p++;
    if (*p)
        *p++ = 0;
    return p;
}
u8 client(u8 *api) {
    char *arg = *(char **)(api + 14), *src, *name, *relative, *local = 0;
    char *spec = (char *)0xba00;
    u8 ok = 0;
    if (strlen(arg) > 155)
        return 1;
#ifdef PROBE
    src = arg;
#else
    src = field(arg);
#endif
    name = field(src);
    relative = field(name);
    if (!*src || !*name)
        goto usage;
    strcpy(spec, "//");
    strcat(spec, src);
    strcat(spec, "/");
    strcat(spec, name);
#ifndef PROBE
    if (!strcmp(arg, "get")) {
        local = field(relative);
        if (!*local || strchr(local, ' ') || fs->find(local))
            goto usage;
    } else if (strcmp(arg, "ls") && strcmp(arg, "cat"))
        goto usage;
    if ((!strcmp(arg, "cat") || local) && !*relative)
        goto usage;
    if (strstr(relative, "..") || strpbrk(relative, "\\:*?"))
        goto usage;
#endif
    if (!remoteStart(spec)) {
        remoteStop();
        text("SMB SESSION ERROR\n");
        return 1;
    }
#ifdef PROBE
    text(dialect == 0x210 ? "SMB 2.1 " : "SMB 2.0.2 ");
    text(guest == 1 ? "GUEST SHARE OK\n" : "NULL SHARE OK\n");
    ok = 1;
#else
    if (!strcmp(arg, "ls"))
        ok = remoteList(relative);
    else {
        if (local)
            destination = fs->create(local, 0);
        if (!local || destination)
            ok = remoteReadRange(relative, 0, 0);
        if (destination && !ok)
            fs->unlink(local, 0);
        if (ok && local)
            text("SMB GET OK\n");
    }
#endif
    remoteStop();
    if (!ok)
        text("SMB IO ERROR\n");
    return !ok;
usage:
    text("smb ls|cat|get IP SHARE [PATH [NEWFILE]]\n");
    return 1;
}
