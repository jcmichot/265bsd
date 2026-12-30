/* Pascal real: signed magnitude encoded as a signed rank. Positive ranks
 * use 5 exponent and 10 fraction bits. Internal evaluation uses 12
 * fractional guard bits. No infinities, denormals or NaNs. */
#define ONE 4096L
#define PI12 12868L
static long unpack16(int n)
{
    int e;
    long m;
    if (!n)
        return 0;
    if (n < 0)
        return -unpack16(-n);
    e = (n >> 10) - 13;
    m = 1024 + (n & 1023);
    return e < 0 ? m >> (-e) : m << e;
}
static int pack16(long x)
{
    int e = 13, neg = x < 0;
    if (!x)
        return 0;
    if (neg)
        x = -x;
    while (x >= 2048) {
        x = (x + 1) >> 1;
        e++;
    }
    while (x < 1024) {
        x <<= 1;
        e--;
    }
    if (e > 30)
        fault("real overflow");
    e = (e << 10) + (int)x - 1024;
    return neg ? -e : e;
}
static long product(long x, long y)
{
    int shift = 12, neg = (x < 0) != (y < 0);
    if (x < 0)
        x = -x;
    if (y < 0)
        y = -y;
    while (x > 32767L || y > 32767L) {
        if (!shift)
            fault("real product");
        if (x > y)
            x >>= 1;
        else
            y >>= 1;
        shift--;
    }
    x = (x * y) >> shift;
    return neg ? -x : x;
}
static long ratio(long x, long y)
{
    long whole, frac;
    int i, neg = (x < 0) != (y < 0);
    if (!y)
        fault("real divide by zero");
    if (x < 0)
        x = -x;
    if (y < 0)
        y = -y;
    whole = x / y;
    if (whole > 65504L)
        fault("real quotient");
    x %= y;
    frac = 0;
    for (i = 0; i < 12; i++) {
        x <<= 1;
        frac <<= 1;
        if (x >= y) {
            frac++;
            x -= y;
        }
    }
    x = whole * ONE + frac;
    return neg ? -x : x;
}
BINARY(40)
{
    long x = unpack16(a), scale = 1, part;
    int i, n = 0, width = b / 10, places = b % 10, neg = x < 0;
    char digits[12];
    if (places > 4 || places < 0 || width > 255)
        fault("real format");
    if (neg)
        x = -x;
    for (i = 0; i < places; i++)
        scale *= 10;
    part = ((x % ONE) * scale + ONE / 2) / ONE;
    x = x / ONE + part / scale;
    for (i = 0; i < places; i++) {
        digits[n++] = '0' + part % 10;
        part /= 10;
    }
    if (places)
        digits[n++] = '.';
    do {
        digits[n++] = '0' + x % 10;
        x /= 10;
    } while (x);
    if (neg)
        digits[n++] = '-';
    while (width-- > n)
        putchar(' ');
    while (n)
        putchar(digits[--n]);
    return 0;
}
BINARY(41) { return pack16(a * ONE + unpack16(b)); }
BINARY(42)
{
    if (!b)
        fault("decimal");
    return pack16((a * ONE + b / 2) / b);
}
int z43(int n) { return pack16(n * ONE); }
BINARY(44) { return pack16(unpack16(a) + unpack16(b)); }
BINARY(45) { return pack16(unpack16(a) - unpack16(b)); }
BINARY(46) { return pack16(product(unpack16(a), unpack16(b))); }
BINARY(47) { return pack16(ratio(unpack16(a), unpack16(b))); }
int z50(int n)
{
    long x = unpack16(n), r;
    if (x < 0)
        fault("sqrt");
    if (!x)
        return 0;
    r = x > ONE ? x : ONE;
    while (r > ratio(x, r) + 1)
        r = (r + ratio(x, r)) / 2;
    return pack16(r);
}
int z51(int n)
{
    long x = unpack16(n);
    return pack16(product(x, x));
}
static int sine(long x)
{
    long y;
    x %= 2 * PI12;
    if (x > PI12)
        x -= 2 * PI12;
    if (x < -PI12)
        x += 2 * PI12;
    if (x > PI12 / 2)
        x = PI12 - x;
    if (x < -PI12 / 2)
        x = -PI12 - x;
    y = product(x, x);
    return pack16(product(x, ONE - product(y, ONE / 6 - product(y, ONE / 120 - y / 5040))));
}
int z52(int n) { return sine(unpack16(n)); }
int z53(int n) { return sine(unpack16(n) + PI12 / 2); }
int z54(int n)
{
    long x = unpack16(n), y, r;
    int inv, around, i, neg = x < 0;
    if (neg)
        x = -x;
    inv = x > ONE;
    if (inv)
        x = ratio(ONE, x);
    around = x > 1696;
    if (around)
        x = ratio(x - ONE, x + ONE);
    y = product(x, x);
    r = 0;
    for (i = 11; i > 0; i -= 2)
        r = ONE / i - product(y, r);
    r = product(x, r);
    if (around)
        r += PI12 / 4;
    if (inv)
        r = PI12 / 2 - r;
    return pack16(neg ? -r : r);
}
int z55(int n)
{
    long x = unpack16(n), r = ONE;
    int i, k = 0;
    if (x > 45426L)
        fault("exp");
    if (x < -37000L)
        return 0;
    while (x > 1419) {
        x -= 2839;
        k++;
    }
    while (x < -1419) {
        x += 2839;
        k--;
    }
    for (i = 7; i; i--)
        r = ONE + product(r, x) / i;
    return pack16(k < 0 ? r >> (-k) : r << k);
}
int z56(int n)
{
    long x = unpack16(n), y, r = 0;
    int i, k = 0;
    if (x <= 0)
        fault("ln");
    while (x >= 2 * ONE) {
        x >>= 1;
        k++;
    }
    while (x < ONE) {
        x <<= 1;
        k--;
    }
    x = ratio(x - ONE, x + ONE);
    y = product(x, x);
    for (i = 9; i > 0; i -= 2)
        r = ONE / i + product(r, y);
    return pack16(k * 2839L + 2 * product(x, r));
}
int z57(int n) { return n < 0 ? -n : n; }
int z58(int n)
{
    long x = unpack16(n);
    return (x + (x < 0 ? -2048 : 2048)) / ONE;
}
int z59(int n) { return unpack16(n) / ONE; }
