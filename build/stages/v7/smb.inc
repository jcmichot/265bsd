/* Guest SMB2 backend derived from SMBXFS-65 WIP2. */
#define NFS_ONLY
#include "socket.h"

#undef PACKET
/* CS direct GET only. The 4-byte prefix and 80-byte READ header put
 * the data on a page boundary. CAP includes the SMB header. */
#define PACKET ((u8 *)0xa7ac)
#define PDU (PACKET + 4)
#define BODY (PDU + 64)
#define CAP 4176
#define W(p) (*(u16 *)(p))
#define D(p) (*(u32 *)(p))
static u8 session[8], tree[4], peer[4];
static u16 length, mid, dialect;
static u32 status;
static u8 commandId, guest;
static char *server, *share, *path;

static u8 connect445(void) {
    u16 t = POLLS;
    if (!slot || !rd(15))
        return 0;
    /* Keep using the kernel's ephemeral sequence even across UDP mounts. */
    if (source < 49152u)
        source = 49152u;
    if (!openport(CTRL, source++, 1))
        return 0;
    target(CTRL, peer, 445);
    if (!op(CTRL, 4)) {
        op(CTRL, 16);
        return 0;
    }
    while (--t) {
        if (rd(CTRL + 3) == 0x17)
            return 1;
        if (rd(CTRL + 2) & 8)
            break;
    }
    op(CTRL, 16);
    return 0;
}
/* TCP boundaries need not match either the prefix or the SMB body. */
static u8 exact(u8 *p, u16 left) {
    u16 n, t = POLLS;
    while (left) {
        n = recvbuf(CTRL, p, left);
        if (n) {
            p += n;
            left -= n;
            t = POLLS;
        } else if (!--t || rd(CTRL + 3) != 0x17)
            return 0;
    }
    return 1;
}
static void request(u8 cmd, u8 size) {
    memset(PACKET, 0, 256);
    memcpy(PDU, "\xfeSMB", 4);
    PDU[4] = 64;
    PDU[12] = commandId = cmd;
    PDU[14] = 1;
    W(PDU + 24) = mid;
    memcpy(PDU + 36, tree, 4);
    memcpy(PDU + 40, session, 8);
    BODY[0] = size;
}
static u8 exchange(u16 bytes) {
    bytes += 64;
    PACKET[2] = bytes >> 8;
    PACKET[3] = bytes;
    {
        u16 got, t = POLLS;
        if (!sendbuf(CTRL, PACKET, bytes + 4))
            return 0;
        do {
            got = recvbuf(CTRL, PACKET, 2048);
            if (!got && (!--t || rd(CTRL + 3) != 0x17))
                return 0;
        } while (!got);
        if (got < 4) {
            if (!exact(PACKET + got, 4 - got))
                return 0;
            got = 4;
        }
        length = ((u16)PACKET[2] << 8) | PACKET[3];
        if (W(PACKET) || length < 66 || length > CAP || got > length + 4 ||
            !exact(PACKET + got, length + 4 - got))
            return 0;
    }
    if (memcmp(PDU, "\xfeSMB", 4) || W(PDU + 4) != 64 || W(PDU + 12) != commandId ||
        !(PDU[16] & 1) || (PDU[16] & 10) || D(PDU + 20) || D(PDU + 24) != mid || D(PDU + 28) ||
        !W(PDU + 14))
        return 0;
    if (commandId > 1 && memcmp(PDU + 40, session, 8))
        return 0;
    if (commandId > 3 && memcmp(PDU + 36, tree, 4))
        return 0;
    status = D(PDU + 8);
    return ++mid != 0;
}
static u8 success(u16 bytes, u8 size) {
    return exchange(bytes) && !status && length >= 64 + (size & 254) && W(BODY) == size;
}
/* Raw NTLMSSP anonymous exchange. No secret, no challenge response.
 * The anonymous LM field is the single zero byte required on the wire. */
static u8 login(void) {
    u8 i, *token = BODY + 24;
    request(0, 36);
    BODY[2] = 2;
    BODY[4] = 1;
    W(BODY + 36) = 0x202;
    W(BODY + 38) = 0x210;
    if (!success(40, 65) || (BODY[2] & 2))
        return 0;
    dialect = W(BODY + 4);
    if (dialect != 0x202 && dialect != 0x210)
        return 0;
    request(1, 25);
    BODY[3] = 1;
    BODY[12] = 88;
    BODY[14] = 32;
    memcpy(token, "NTLMSSP", 7);
    token[8] = 1;
    D(token + 12) = 0x00080205UL;
    if (!exchange(56) || status != 0xc0000016UL || length < 72 || W(BODY) != 9)
        return 0;
    memcpy(session, PDU + 40, 8);
    request(1, 25);
    BODY[3] = 1;
    BODY[12] = 88;
    BODY[14] = 65;
    memcpy(token, "NTLMSSP", 7);
    token[8] = 3;
    token[12] = token[14] = 1;
    for (i = 16; i <= 56; i += 8)
        token[i] = 64;
    D(token + 60) = 0x00080a01UL;
    if (!success(89, 9) || memcmp(session, PDU + 40, 8))
        return 0;
    guest = BODY[2];
    return guest == 1 || guest == 2;
}
/* Input is bounded by the command line and by an explicit 200-byte limit. */
static u16 wide(u8 *p, const char *s) {
    u16 n = 0;
    while (*s) {
        p[n++] = *s == '/' ? 92 : *s;
        p[n++] = 0;
        s++;
    }
    return n;
}
static u8 attach(void) {
    u16 n;
    request(3, 9);
    BODY[4] = 72;
    n = wide(BODY + 8, "//");
    n += wide(BODY + 8 + n, server);
    n += wide(BODY + 8 + n, "/");
    n += wide(BODY + 8 + n, share);
    W(BODY + 6) = n;
    if (!success(8 + n, 16) || BODY[2] != 1 || (W(BODY + 4) & 0x8000))
        return 0;
    memcpy(tree, PDU + 36, 4);
    return 1;
}

static u8 fid[16];
static u8 openFile(u8 dir) {
    u16 n;
    request(5, 57);
    BODY[4] = 2;         /* Impersonation */
    W(BODY + 24) = 0x81; /* read data/list directory + read attributes */
    BODY[32] = 7;
    BODY[36] = 1; /* share all, FILE_OPEN */
    BODY[40] = dir ? 1 : 64;
    BODY[44] = 120;
    n = wide(BODY + 56, path);
    W(BODY + 46) = n;
    if (!success(56 + (n ? n : 1), 89))
        return 0;
    memcpy(fid, BODY + 64, 16);
    return 1;
}
void remoteStop(void) {
    if (slot) {
        op(CTRL, 8);
        op(CTRL, 16);
    }
}
u8 remoteStart(char *spec) {
    if (strncmp(spec, "//", 2))
        return 0;
    server = spec + 2;
    share = strchr(server, '/');
    if (!share)
        return 0;
    *share++ = 0;
    cursor = server;
    if (!*share || strpbrk(share, "/\\:") || !parseip(peer) || *cursor)
        return 0;
    if (!connect445())
        return 0;
    return login() && attach();
}
static u8 closeFile(void) {
    request(6, 24);
    memcpy(BODY + 8, fid, 16);
    return success(24, 60);
}
#if defined(FETCH_ONLY) || defined(SMB_COMMAND)
u8 remoteReadRange(char *relative, u32 pos, u32 left) {
    u16 n, start, want;
    path = relative;
    if (!openFile(0) || D(BODY + 52))
        return 0;
#ifdef SMB_COMMAND
    left = D(BODY + 48);
#else
    if (pos > D(BODY + 48) || left > D(BODY + 48) - pos)
        return 0;
#endif
    while (left) {
        want = left > 4096 ? 4096 : (u16)left;
        request(8, 49);
        W(BODY + 4) = want;
        D(BODY + 8) = pos;
        memcpy(BODY + 16, fid, 16);
        if (!success(49, 17) || D(BODY + 4) > want)
            return 0;
        n = W(BODY + 4);
        start = BODY[2];
        if (!n || start < 80 || start > length || n > length - start || !chunk(PDU + start, n))
            return 0;
        pos += n;
        left -= n;
    }
    return closeFile();
}
#endif
#ifndef FETCH_ONLY
/* FILE_DIRECTORY_INFORMATION gives names, file lengths and attributes
 * without an extra CREATE per file. Never follow a reparse point. */
u8 remoteList(char *relative) {
    u16 p, end, n, next, i;
    u8 first = 1, *r;
    char *name = (char *)0xb900;
    u16 pages = 128;
    path = relative;
    if (!openFile(1))
        return 0;
    while (pages--) {
        request(14, 33);
        BODY[2] = 1;
        BODY[3] = first;
        memcpy(BODY + 8, fid, 16);
        /* Repeat the search pattern when resuming enumeration. */
        BODY[24] = 96;
        BODY[26] = 2;
        BODY[32] = '*';
        W(BODY + 28) = 1536;
        if (!exchange(34))
            return 0;
        first = 0;
        if (status == 0x80000006UL || status == 0xc000000fUL)
            return closeFile();
        if (status || length < 72 || W(BODY) != 9 || D(BODY + 4) > 1536)
            return 0;
        p = W(BODY + 2);
        n = W(BODY + 4);
        if (p < 72 || p > length || !n || n > length - p)
            return 0;
        end = p + n;
        for (;;) {
            r = PDU + p;
            if (end - p < 64 || D(r) > end - p || D(r + 60) > end - p - 64)
                return 0;
            next = W(r);
            n = W(r + 60);
            if (!n || (n & 1) || (next && next < 64 + n))
                return 0;
            if (!(W(r + 56) & 0x400)) {
                if (n > 510 || D(r + 44))
                    return 0;
                for (i = 0; i < n; i += 2) {
                    if (r[65 + i] || r[64 + i] < 32 || r[64 + i] >= 127)
                        return 0;
                    name[i >> 1] = r[64 + i];
                }
                name[n >> 1] = 0;
                if (strcmp(name, ".") && strcmp(name, "..") &&
                    !entry(name, !!(r[56] & 16), D(r + 40)))
                    return 0;
            }
            if (!next)
                break;
            p += next;
        }
    }
    return 0;
}
#endif
