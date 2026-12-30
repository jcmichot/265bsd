/* Channel zero is the terminal. The file names are supplied by the
 * Pascal program; RESET never creates or truncates a missing file. */
typedef struct {
    char path[48];
    int mode, look, valid;
#ifdef PASCAL_X80
    unsigned ino;
    unsigned long pos;
#else
    FILE *fp;
#endif
} TextFile;
static TextFile channels[5], *stream = channels;
int z10(int f)
{
    if (f < 0 || f > 4)
        fault("bad channel");
    stream = channels + f;
    return 0;
}
int z11(int c)
{
    unsigned n;
    if (!c)
        stream->path[0] = 0;
    else {
        n = strlen(stream->path);
        if (n >= 47)
            fault("filename");
        stream->path[n] = c;
        stream->path[n + 1] = 0;
    }
    return 0;
}
int z12(int mode)
{
    TextFile *f = stream;
    if (f == channels)
        fault("terminal");
#ifdef PASCAL_X80
    f->pos = 0;
    if (mode) {
        f->ino = vol->find(f->path);
        if (f->ino && (vol->mode(f->ino) & 0170000) != REGULAR)
            fault("file type");
        if (mode == 2) {
            if (!f->ino)
                f->ino = vol->create(f->path, 0);
            else if (!vol->truncate(f->ino))
                fault("truncate");
        }
        if (!f->ino)
            fault("open");
    }
#else
    if (f->fp)
        fclose(f->fp);
    f->fp = mode ? fopen(f->path, mode == 1 ? "r" : "w") : NULL;
    if (mode && !f->fp)
        fault("open");
#endif
    f->look = 0;
    f->mode = mode;
    return 0;
}
static void sendbyte(int c)
{
    unsigned char b = c;
    if (stream == channels) {
        putchar(b);
        return;
    }
    if (stream->mode != 2)
        fault("not writable");
#ifdef PASCAL_X80
    if (vol->write(stream->ino, stream->pos++, &b, 1) != 1)
        fault("file write");
#else
    fputc(b, stream->fp);
#endif
}
static int peekch(TextFile *f)
{
    int c;
#ifdef PASCAL_X80
    unsigned char b;
#endif
    if (f->look)
        return f->look - 1;
    if (f != channels && f->mode != 1)
        fault("not readable");
#ifdef PASCAL_X80
    if (f == channels) {
        os->refresh();
        c = os->getkey();
        if (c == 13)
            c = 10;
        putchar(c);
    } else {
        if (f->pos >= vol->size(f->ino))
            return -1;
        if (vol->read(f->ino, f->pos++, &b, 1) != 1)
            fault("file read");
        c = b;
    }
#else
    c = fgetc(f == channels ? stdin : f->fp);
#endif
    f->look = c + 1;
    return c;
}
int z15(int unused)
{
    int c = peekch(stream);
    (void)unused;
    if (c < 0)
        fault("end of file");
    stream->look = 0;
    return c;
}
int z16(int unused)
{
    int c, neg, n = 0;
    (void)unused;
    do
        c = z15(0);
    while (c <= 32);
    neg = c == '-';
    if (neg || c == '+')
        c = z15(0);
    if (c < '0' || c > '9')
        fault("integer input");
    for (;;) {
        if (n < -3276 || (n == -3276 && c > '7' + neg))
            fault("integer overflow");
        n = n * 10 - (c - '0');
        c = peekch(stream);
        if (c < '0' || c > '9')
            break;
        stream->look = 0;
    }
    return neg ? n : -n;
}
int z17(int unused)
{
    int c;
    (void)unused;
    while ((c = peekch(stream)) >= 0) {
        stream->look = 0;
        if (c == 10)
            break;
    }
    return 0;
}
int z18(int f) { return peekch(channels + f) < 0; }
int z19(int f)
{
    int c = peekch(channels + f);
    return c == 10 || c < 0;
}
static int printint(int n, int width)
{
    char buf[7];
    int neg = n < 0, i = 0;
    if (!neg)
        n = -n;
    do {
        buf[i++] = '0' - n % 10;
        n /= 10;
    } while (n);
    if (neg)
        buf[i++] = '-';
    while (width > i) {
        sendbyte(' ');
        width--;
    }
    while (i)
        sendbyte(buf[--i]);
    return 0;
}
static int printchar(int n, int width)
{
    while (width > 1) {
        sendbyte(' ');
        width--;
    }
    sendbyte(n);
    return 0;
}

/* Typed files have a Pascal buffer variable. RESET fills it; GET consumes
 * the next complete component. Truncated components are an I/O fault. */
static int component(int id)
{
    int lo, hi;
    z10(id);
    lo = peekch(stream);
    stream->valid = lo >= 0;
    if (lo < 0) {
        z10(0);
        return 0;
    }
    lo = z15(0);
    if (stream->valid && stream->mode != 1)
        fault("input mode");
    hi = 0;
    if (id > 0)
        hi = z15(0);
    z10(0);
    return (short)(lo | ((unsigned)hi << 8));
}
int z90(int id) { return component(id); }
int z91(int id) { return !channels[id].valid; }
static int binaryput(int id, int n)
{
    z10(id);
    sendbyte(n);
    sendbyte((unsigned)n >> 8);
    z10(0);
    return 0;
}
int z93(int id)
{
    int c;
    z10(id);
    c = peekch(stream);
    stream->valid = c >= 0;
    if (c >= 0)
        c = z15(0);
    z10(0);
    return c < 0 ? 0 : c;
}
static int byteput(int id, int n)
{
    z10(id);
    sendbyte(n);
    z10(0);
    return 0;
}
