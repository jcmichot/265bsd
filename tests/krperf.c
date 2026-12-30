/*
 * Independent, bounded 16-bit K&R workloads for the native PCC backend.
 * Each measured call returns a checksum. Only main performs output.
 */
counted()
{
    int i, s;
    s = 0;
    for (i = 0; i < 1000; i++)
        s += i & 15;
    return s;
}

constants()
{
    int i, s;
    s = 0;
    for (i = 0; i < 500; i++)
        s += (i * 3 + i * 8 + i / 4 + i % 8) & 31;
    return s;
}

indexed()
{
    int a[8], i, j, s;
    for (i = 0; i < 8; i++)
        a[i] = i + 1;
    s = 0;
    for (j = 0; j < 100; j++)
        for (i = 0; i < 8; i++)
            s += a[i];
    return s;
}

pointers()
{
    int a[8], *p, i, j, s;
    for (i = 0; i < 8; i++)
        a[i] = i + 1;
    s = 0;
    for (j = 0; j < 100; j++) {
        p = a;
        for (i = 0; i < 8; i++)
            s += *p++;
    }
    return s;
}

combine(a, b)
int a, b;
{
    return a * 3 + b;
}

calls()
{
    int i, s;
    s = 0;
    for (i = 0; i < 500; i++)
        s += combine(i, 7) & 31;
    return s;
}

branches()
{
    int i, s;
    s = 0;
    for (i = 0; i < 1000; i++) {
        if (i < 256)
            s += i & 7;
        else if (i < 600)
            s += i & 3;
        else
            s += i & 15;
    }
    return s;
}

/* Sort eight permutations, verify every output and count inversions. */
sorting()
{
    int a[16], i, j, k, v, moves;
    moves = 0;
    for (k = 0; k < 8; k++) {
        for (i = 0; i < 16; i++)
            a[i] = (i * 7 + k) & 15;
        for (i = 1; i < 16; i++) {
            v = a[i];
            j = i;
            while (j > 0 && a[j - 1] > v) {
                a[j] = a[j - 1];
                moves++;
                j--;
            }
            a[j] = v;
        }
        for (i = 0; i < 16; i++)
            if (a[i] != i)
                return -1;
    }
    return moves;
}

main()
{
    if (counted() != 7468)
        return 1;
    if (constants() != 7744)
        return 2;
    if (indexed() != 3600)
        return 3;
    if (pointers() != 3600)
        return 4;
    if (calls() != 7766)
        return 5;
    if (branches() != 4412)
        return 6;
    if (sorting() != 460)
        return 7;
    puts("KR PASS");
    return 0;
}
