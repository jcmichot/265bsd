/*
 * NFSv3 over UDP for a foreground X80 command. The enclosing translation
 * unit supplies entry(name,isDirectory,size) and chunk(data,length).
 * Both callbacks consume their buffers synchronously, returning 1 on success.
 * No global W5100 reset: only socket 0 belongs to this command.
 */
#define NFS_ONLY
#include "socket.h"

#define N3_TX ((u8 *)0xb600u) /* 512 bytes, persistent during a READ loop */
#define N3_FH ((u8 *)0xb800u) /* length byte followed by at most 64 bytes */
#define N3_DIR ((u8 *)0xb841u)
#define N3_COOKIE ((u8 *)0xb882u) /* cookie and cookieverf */
#define N3_PAGE ((u8 *)0xb200u)   /* READDIR page during child LOOKUPs */
#ifndef N3_COUNT
#define N3_COUNT 1024u /* two aligned V7 blocks, below UDP MTU */
#endif

#ifdef N3_LEGACY
/* Existing kernel's nfs.o BSS preserves host and root across invocations. */
extern u8 mountedNFS;
#define n3Host (&mountedNFS - 70)
#define n3Root (&mountedNFS - 66)
#else
static u8 n3Host[4], n3Root[65];
#endif

static u8 *n3At, *n3End, n3Error;
static u16 n3Length, n3Port;
/* The original kernel reserves a 16-bit XID in its nfs.o DATA segment. */
#define n3Xid (*(u16 *)0x6566u)

/* The fixed part of an ONC RPC v2 call with AUTH_SYS (UID/GID 65534).
 * XID, program and procedure are patched before sending. */
static const u8 n3Prefix[68] = {
    0, 0, 0, 0, 0,   0,   0, 0, 0,   0,   0, 2, 0, 1, 0x86, 0xa3, 0, 0,   0,   3,   0,   0,   0,
    0, 0, 0, 0, 1,   0,   0, 0, 28,  0,   0, 0, 1, 0, 0,    0,    6, 'a', 'p', 'p', 'l', 'e', '2',
    0, 0, 0, 0, 255, 254, 0, 0, 255, 254, 0, 0, 0, 0, 0,    0,    0, 0,   0,   0,   0,   0};
static void n3Put(u8 *p, u16 n) {
    p[0] = p[1] = 0;
    p[2] = n >> 8;
    p[3] = n;
}
static u16 n3Word(u8 *p) { return ((u16)p[0] << 8) | p[1]; }
static void n3Opaque(const void *src, u16 n) {
    u8 *p = N3_TX + n3Length;
    if (n > 255 || n3Length + n + 7 > 512) {
        n3Error = 1;
        return;
    }
    n3Put(p, n);
    memcpy(p + 4, src, n);
    n3Length += 4 + n;
    while (n3Length & 3)
        N3_TX[n3Length++] = 0;
}
static void n3Begin(u8 proc) {
    memcpy(N3_TX, n3Prefix, sizeof n3Prefix);
    n3Length = sizeof n3Prefix;
    n3Error = 0;
    N3_TX[15] = proc ? 0xa3 : 0xa5; /* MOUNT program, MNT */
    N3_TX[23] = proc ? proc : 1;
    if (proc)
        n3Opaque(N3_FH + 1, *N3_FH);
}
static u8 *n3Take(u16 n) {
    u8 *p = n3At;
    if (n3Error || n > n3End - p) {
        n3Error = 1;
        return PACKET;
    }
    n3At += n;
    return p;
}
static u16 n3Get(void) {
    u8 *p = n3Take(4);
    if (n3Error || p[0] || p[1]) {
        n3Error = 1;
        return 0;
    }
    return n3Word(p + 2);
}
#ifdef MOUNT_DIAGNOSTICS
/* Retain the last operation even after the socket has been closed. */
static u16 mountPort, mountStatus;
static const char *mountIssue;
#endif
static u8 n3RPC(u16 port, u16 cap) {
    u16 count, t = POLLS, n;
    if (n3Error)
        return 0;
#ifdef MOUNT_DIAGNOSTICS
    mountPort = port;
    mountIssue = "send failed";
#endif
    ++n3Xid;
    N3_TX[2] = n3Xid >> 8;
    N3_TX[3] = n3Xid;
    if (n3Port != port) {
        target(CTRL, n3Host, port);
        n3Port = port;
    }
    if (!sendbuf(CTRL, N3_TX, n3Length))
        return 0;
#ifdef MOUNT_DIAGNOSTICS
    mountIssue = "timeout";
#endif
    /* UDP delivers the header and payload atomically. Read them together. */
    while (--t && !stable(CTRL + 38)) {
    }
    if (!t)
        return 0;
    count = recvbuf(CTRL, PACKET, cap);
#ifdef MOUNT_DIAGNOSTICS
    mountIssue = "invalid RPC reply";
#endif
    if (count < 36 || count - 8 != n3Word(PACKET + 6) || memcmp(PACKET, n3Host, 4) ||
        n3Word(PACKET + 4) != port || memcmp(PACKET + 8, N3_TX, 4))
        return 0;
    n3At = PACKET + 12;
    n3End = PACKET + count;
    if (n3Get() != 1 || n3Get() != 0)
        return 0;
    n3Get();
    n = n3Get();
    if (n > 400)
        return 0;
    n3Take((n + 3) & ~3u);
#ifdef MOUNT_DIAGNOSTICS
    mountStatus = n3Get();
    if (mountStatus || n3Error) {
        mountIssue = "RPC failure";
        return 0;
    }
    mountStatus = n3Get();
    if (n3Error)
        return 0;
    mountIssue = mountStatus == 13 ? "access denied" :
                 mountStatus == 2 ? "not found" :
                 mountStatus ? "server error" : "index or reply error";
    return !mountStatus;
#else
    return !n3Get() && !n3Get() && !n3Error;
#endif
}
static u8 n3Handle(u8 *out) {
    u16 n = n3Get();
    if (!n || n > 64)
        return 0;
    *out = n;
    memcpy(out + 1, n3Take((n + 3) & ~3u), n);
    return !n3Error;
}
static u8 n3Open(void) {
    n3Port = 0;
    return slot && openport(CTRL, 900, 2);
}
void remoteStop(void) {
    if (slot)
        op(CTRL, 16);
}
u8 remoteStart(char *spec) {
    u16 port;
    cursor = spec;
    if (!parseip(n3Host) || *cursor++ != ' ' || !decimal(65535u, &port) || !port ||
        *cursor++ != ' ' || *cursor != '/' || !n3Open())
        return 0;
    n3Begin(0);
    n3Opaque(cursor, strlen(cursor));
    if (n3RPC(port, 1536) && n3Handle(n3Root))
        return 1;
    remoteStop();
    return 0;
}
static u8 n3Lookup(char *name, u16 n) {
    n3Begin(3);
    n3Opaque(name, n);
    return n3RPC(2049, 512) && n3Handle(N3_FH);
}
static u8 n3Resolve(char *path) {
    char *start;
    memcpy(N3_FH, n3Root, 65);
    while (*path) {
        while (*path == '/')
            path++;
        if (!*path)
            break;
        start = path;
        while (*path && *path != '/')
            path++;
        if ((path - start == 2 && !strncmp(start, "..", 2)) || !n3Lookup(start, path - start))
            return 0;
    }
    return 1;
}
#ifndef N3_READ_ONLY
#ifndef N3_LEGACY
static u8 n3Describe(char *name, u16 len) {
    u8 *attr;
    u32 size;
    memcpy(N3_FH, N3_DIR, 65);
    if (!n3Lookup(name, len))
        return 0;
    if (!n3Get()) {
        if (n3Error)
            return 0;
        n3Begin(1); /* GETATTR when LOOKUP omitted optional attributes */
        if (!n3RPC(2049, 512))
            return 0;
    }
    attr = n3Take(84);
    if (n3Error)
        return 0;
    if (attr[3] != 1 && attr[3] != 2)
        return 1; /* no devices, links or pipes */
    if (attr[3] == 1 && (n3Word(attr + 20) || n3Word(attr + 22)))
        return 0;
    size = ((u32)n3Word(attr + 24) << 16) | n3Word(attr + 26);
    return entry(name, attr[3] == 2, size);
}
#endif
/* Keep a bounded page in the upper part of the receive area. Child LOOKUPs
 * are limited to the lower 512 bytes. No recursive RPC or 2nd page buffer. */
u8 remoteList(char *relative) {
    u16 len, n, pages = 1024;
    char *name;
    u8 *resume, *end;
    if (!n3Resolve(relative))
        return 0;
    memcpy(N3_DIR, N3_FH, 65);
    memset(N3_COOKIE, 0, 16);
    while (pages--) {
        memcpy(N3_FH, N3_DIR, 65);
        n3Begin(16);
        memcpy(N3_TX + n3Length, N3_COOKIE, 16);
        n3Put(N3_TX + n3Length + 16, 768);
        n3Length += 20;
        if (!n3RPC(2049, 1536))
            return 0;
        if (n3Get())
            n3Take(84);
        memcpy(N3_COOKIE + 8, n3Take(8), 8);
        n = n3End - n3At;
        if (n3Error || n > 1024)
            return 0;
        memmove(N3_PAGE, n3At, n);
        n3At = N3_PAGE;
        n3End = N3_PAGE + n;
        while (n3Get() && !n3Error) {
            n3Take(8);
            len = n3Get();
            if (n3Error || !len || len > 255)
                return 0;
            name = (char *)n3Take((len + 3) & ~3u);
            memcpy(N3_COOKIE, n3Take(8), 8);
            if (n3Error)
                return 0;
            name[len] = 0; /* cookie already saved */
            if (strlen(name) != len || strchr(name, '/'))
                return 0;
            if (!strcmp(name, ".") || !strcmp(name, ".."))
                continue;
            resume = n3At;
            end = n3End;
#ifdef N3_LEGACY
            if (!entry(name, 0, 0))
                return 0;
#else
            if (!n3Describe(name, len))
                return 0;
#endif
            n3At = resume;
            n3End = end;
        }
        if (n3Get() && !n3Error)
            return 1;
        if (n3Error)
            return 0;
    }
    return 0;
}
#endif
#ifndef N3_LIST_ONLY
/* A READ request is built once. Subsequent requests change only XID,
 * 32-bit file offset and transfer count. Payload goes directly to chunk. */
static u8 n3Stream(char *relative, u32 pos, u32 left, u8 exact) {
    u16 n, eof, want;
    u8 *tail, *payload;
    if (!n3Resolve(relative))
        return 0;
    n3Begin(6);
    tail = N3_TX + n3Length;
    n3Put(tail, 0);
    n3Length += 12;
    while (left) {
        want = left < N3_COUNT ? (u16)left : N3_COUNT;
        tail[4] = pos >> 24;
        tail[5] = pos >> 16;
        tail[6] = pos >> 8;
        tail[7] = pos;
        n3Put(tail + 8, want);
        if (!n3RPC(2049, 1536))
            return 0;
        if (n3Get())
            n3Take(84);
        n = n3Get();
        eof = n3Get();
        if (n > want || eof > 1 || n3Get() != n || n3Error)
            return 0;
        payload = n3Take((n + 3) & ~3u);
        if (n3Error || (n && !chunk(payload, n)))
            return 0;
        pos += n;
        left -= n;
        if (eof)
            return !exact || !left;
        if (!n)
            return 0;
    }
    return exact;
}
u8 remoteRead(char *relative) { return n3Stream(relative, 0, 0xffffffffUL, 0); }
u8 remoteReadRange(char *relative, u32 start, u32 count) {
    if (start > 0xffffffffUL - count)
        return 0;
    return n3Stream(relative, start, count, 1);
}
#endif
