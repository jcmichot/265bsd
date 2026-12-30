/* A set is an immutable 256-bit value. An assignment interns a copy in
 * the persistent pool, while expression results use recyclable scratch.
 * Zero is the empty set. All handles are biased by one. */
static int setscratch[20], nscratch;
static int setbase(int h, int w) { return h ? pload(h - 1 + w) : 0; }
static int settmp(void)
{
    int i = nscratch++;
    if (i >= 20)
        fault("set expression");
    if (!setscratch[i])
        setscratch[i] = 1 + pnew(16);
    return setscratch[i];
}
static int interval(int lo, int hi)
{
    int h = settmp(), j, x;
    unsigned bits;
    if (lo < 0 || hi > 255)
        fault("set range");
    for (j = 0; j < 16; j++) {
        bits = 0;
        for (x = j * 16; x < j * 16 + 16; x++)
            if (x >= lo && x <= hi)
                bits |= 1u << (x & 15);
        heapwrite(h - 1 + j, (short)bits);
    }
    return h;
}
int z20(int n)
{
    if (n < 0 || n > 255)
        fault("set index");
    return interval(n, n);
}
BINARY(21)
{
    int hi = b;
    return interval(a, hi);
}
static int combine(int a, int rhs, int op)
{
    int i, h = settmp(), x, y;
    for (i = 0; i < 16; i++) {
        x = setbase(a, i);
        y = setbase(rhs, i);
        heapwrite(h - 1 + i, op == 0 ? x | y : op == 1 ? x & ~y : x & y);
    }
    return h;
}
BINARY(22) { return combine(a, b, 0); }
BINARY(23) { return combine(a, b, 1); }
BINARY(24) { return combine(a, b, 2); }
BINARY(25)
{
    int h = b;
    if (a < 0 || a > 255)
        fault("set index");
    nscratch = 0;
    return (setbase(h, a >> 4) & (1u << (a & 15))) != 0;
}
static int subset(int lhs, int rhs, int same)
{
    int i, x, y;
    nscratch = 0;
    for (i = 0; i < 16; i++) {
        x = setbase(lhs, i);
        y = setbase(rhs, i);
        if (same ? x != y : (x & ~y) != 0)
            return 0;
    }
    return 1;
}
BINARY(26) { return subset(a, b, 0); }
BINARY(27) { return subset(b, a, 0); }
BINARY(28) { return subset(a, b, 1); }
BINARY(29) { return !subset(a, b, 1); }
#ifdef EXTNUM
BINARY(30)
{
    int i, h = b;
    for (i = 0; i < 16; i++)
        heapwrite(a + i, setbase(h, i));
    nscratch = 0;
    return 0;
}
#else
static int setslots[48];
BINARY(30)
{
    int i, h = b;
    if (a < 0 || a >= 48)
        fault("set slot");
    if (!setslots[a])
        setslots[a] = 1 + pnew(16);
    for (i = 0; i < 16; i++)
        heapwrite(setslots[a] - 1 + i, setbase(h, i));
    nscratch = 0;
    return setslots[a];
}
#endif
