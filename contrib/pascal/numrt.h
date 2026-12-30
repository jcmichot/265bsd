/* Array and heap handles are word offsets. */
static void writeat(unsigned i, int x)
{
    value = x;
    storeword(i);
}
/* Return a pointer only if the entire scalar lives in one valid span.
 * Keep the checked word path across local/page and page/page boundaries.
 * No operation may evict a page while the returned pointer is live. */
static int *scalar(unsigned base, unsigned count)
{
    unsigned end;
    if (base >= 32767u)
        fault("array address");
    end = base + count;
    if (end > 32767u || (base < heapfloor && end > used))
        fault("array address");
    if (end <= capacity)
        return local + base;
    if (base < capacity || ((base - capacity) & 255) + count > 256)
        return 0;
    return address(base);
}
static int movein(int *p, int n)
{
    unsigned base = value;
    int i, *src = scalar(base, n);
    if (src)
        memcpy(p, src, n * 2);
    else
        for (i = 0; i < n; i++)
            p[i] = pload(base + i);
    return 0;
}
static int moveout(int *p, int n)
{
    unsigned base = value;
    int i, *dst = scalar(base, n);
    if (dst) {
        memcpy(dst, p, n * 2);
        if (base >= capacity)
            dirty = 1;
    } else {
        for (i = 0; i < n; i++)
            writeat(base + i, p[i]);
    }
    return 0;
}
int loadtwo(int *p) { return movein(p, 2); }
int loadfour(int *p) { return movein(p, 4); }
int savetwo(int *p) { return moveout(p, 2); }
int savefour(int *p) { return moveout(p, 4); }
/* Value arguments occupy temporary slots until the callee has copied them
 * into its own frame. VAR arguments are direct offsets. */
static int slots = -1;
static unsigned char taken[16];
int startargs(int count)
{
    if (count)
        slots = pnew(4 * count);
    return 0;
}
static int argument(int *p, int n)
{
    int i, base;
    for (i = 0; i < 16 && taken[i]; i++)
        ;
    if (i == 16 || slots < 0)
        fault("argument storage");
    taken[i] = 1;
    base = slots + 4 * i;
    value = base;
    moveout(p, n);
    return base;
}
int argtwo(int *p) { return argument(p, 2); }
int argfour(int *p) { return argument(p, 4); }
static int words;
int copylen(int n)
{
    words = n;
    return 0;
}
int copydata(int dest)
{
    int i, src = value;
    for (i = 0; i < words; i++)
        writeat(dest + i, pload(src + i));
    if (slots >= 0 && src >= slots && src - slots < 64)
        taken[(src - slots) / 4] = 0;
    return 0;
}
#ifdef NUMFILE
/* File components have exactly the in-memory width, without padding.
 * Transfer through a bounded buffer even for a large array of records. */
typedef struct {
    char path[48];
    u16 ino;
    u32 pos;
    int mode, valid;
} ComponentFile;
static ComponentFile files[4], *channel;
static unsigned char transfer[64];
int nfsel(int id)
{
    if (id < 1 || id > 4)
        fault("bad file");
    channel = files + id - 1;
    return 0;
}
int nfname(int c)
{
    int n = strlen(channel->path);
    if (!c)
        n = 0;
    if (n >= 47)
        fault("filename");
    channel->path[n] = c;
    if (c)
        channel->path[n + 1] = 0;
    return 0;
}
int nfmode(int mode)
{
    ComponentFile *f = channel;
    f->pos = 0;
    f->mode = mode;
    f->valid = 0;
    if (!mode)
        return 0;
    f->ino = vol->find(f->path);
    if (f->ino && (vol->mode(f->ino) & 0170000) != REGULAR)
        fault("file type");
    if (mode == 2) {
        if (f->ino && !vol->truncate(f->ino))
            fault("truncate");
        if (!f->ino)
            f->ino = vol->create(f->path, 0);
    }
    if (!f->ino)
        fault("file open");
    return 0;
}
int nfeof(int id)
{
    nfsel(id);
    return !channel->valid;
}
int nfcheck(int id)
{
    nfsel(id);
    if (!channel->valid)
        fault("end of file");
    return 0;
}
static int componentio(int base, int mode)
{
    int n, left = value;
    ComponentFile *f = channel;
    if (f->mode != mode)
        fault("file mode");
    if (mode == 1) {
        u32 remaining = vol->size(f->ino) - f->pos;
        if (!remaining) {
            f->valid = 0;
            return 0;
        }
        if (remaining < 2UL * left)
            fault("truncated component");
    }
    while (left) {
        n = left > 32 ? 32 : left;
        if (mode == 1) {
            if (vol->read(f->ino, f->pos, transfer, n * 2) != n * 2)
                fault("file read");
            value = base;
            moveout((int *)transfer, n);
        } else {
            value = base;
            movein((int *)transfer, n);
            if (vol->write(f->ino, f->pos, transfer, n * 2) != n * 2)
                fault("file write");
        }
        f->pos += n * 2;
        left -= n;
        base += n;
    }
    f->valid = 1;
    return 0;
}
int readcomp(int base) { return componentio(base, 1); }
int sendcomp(int base) { return componentio(base, 2); }
#endif
