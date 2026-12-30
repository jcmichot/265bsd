/* Arrays grow from offset zero. The opposite end of the same paged store
 * holds variable sized blocks. Headers store signed payload lengths.
 * Never retain an address across another page access. */
static void heapwrite(int i, int n)
{
#ifdef PASCAL_X80
    value = n;
    storeword(i);
#else
    pstore(i, n);
#endif
}
static int span(int n) { return n < 0 ? -n : n; }
static int fragmented;
int z1(int n)
{
    int i, k;
    if (n <= 0)
        fault("heap request");
    if (fragmented)
        for (i = heapfloor; i < 32767; i += 1 + span(k)) {
            k = pload(i);
            if (k < 0 && -k >= n) {
                if (-k > n + 1) {
                    heapwrite(i + n + 1, k + n + 1);
                    k = -n;
                }
                heapwrite(i, -k);
                return i + 1;
            }
        }
    if (n >= heapfloor - used)
        fault("heap full");
    heapfloor -= n + 1;
    heapwrite(heapfloor, n);
    return heapfloor + 1;
}
int z3(int p)
{
    int i;
    for (i = heapfloor; i < 32767; i += span(pload(i)) + 1)
        if (i + 1 == p && pload(i) > 0)
            return p;
    fault("invalid pointer");
    return 0;
}
int z2(int p)
{
    int i, k, j;
    i = z3(p) - 1;
    if (i == heapfloor) {
        heapfloor += 1 + pload(i);
        while (heapfloor < 32767 && pload(heapfloor) < 0)
            heapfloor += 1 - pload(heapfloor);
        return 0;
    }
    fragmented = 1;
    heapwrite(i, -pload(i));
    for (i = heapfloor; i < 32767; i = j) {
        k = pload(i);
        j = i + 1 + span(k);
        if (k > 0)
            continue;
        while (j < 32767 && pload(j) < 0)
            j += 1 - pload(j);
        if (i == heapfloor)
            heapfloor = j;
        else
            heapwrite(i, i + 1 - j);
    }
    return 0;
}
