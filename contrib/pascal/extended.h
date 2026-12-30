/* Offsets survive an arena page replacement. The display is saved inside
 * each call frame, so recursion restores the previous lexical environment. */
#include "heap.h"
#define BINARY(n) int op##n(int a)
#define b value
#include "sets.h"
#undef b
#undef BINARY
static int displaySlots[117], previous;
int dget(int index) { return displaySlots[index]; }
int bindvar(int index)
{
    displaySlots[index] = value;
    return 0;
}
int enterframe(int index)
{
    int i, base = value, pos = pnew(10);
    heapwrite(pos, previous);
    for (i = 0; i < 9; i++)
        heapwrite(pos + 1 + i, displaySlots[index + i]);
    displaySlots[index] = base;
    previous = pos;
    return 0;
}
int dpop(int index)
{
    int i;
    for (i = 0; i < 9; i++)
        displaySlots[index + i] = pload(previous + 1 + i);
    previous = pload(previous);
    return 0;
}
int pd(int slot)
{
    if (pload(slot + 1))
        fault("invalid pointer");
    return z3(pload(slot));
}
int allocateptr(int slot)
{
    int size = value;
    heapwrite(slot, z1(size));
    heapwrite(slot + 1, 0);
    return 0;
}
int pf(int slot)
{
    z2(pd(slot));
    heapwrite(slot, 0);
    heapwrite(slot + 1, 0);
    return 0;
}
/* Reserve expression scratch before entering any routine. SET variables
 * themselves occupy sixteen words in the enclosing frame or record. */
int xsinit(int unused)
{
    int i;
    (void)unused;
    for (i = 0; i < 20; i++)
        setscratch[i] = 1 + pnew(16);
    return 0;
}
