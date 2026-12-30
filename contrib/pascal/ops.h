/* The native PCC passes its first argument in AX and the second on the
 * hardware stack. array.s adapts the latter to the shared value word. */
#ifdef PASCAL_X80
#define BINARY(n) int op##n(int a)
#define b value
#else
#define BINARY(n) int z##n(int a, int b)
#endif
#ifdef SETLIB
#include "sets.h"
#endif
int z31(int n) { return n + 1; }
int z32(int n) { return n - 1; }
int z33(int n) { return n & 1; }
int z34(int n) { return n * n; }
int z35(int n) { return n < 0 ? -n : n; }
BINARY(36)
{
    if (a > b)
        fault("subrange high");
    return a;
}
BINARY(37)
{
    if (a < b)
        fault("subrange low");
    return a;
}
#ifdef MATHLIB
#include "math16.h"
#endif
#undef b
#undef BINARY
#ifdef PASCAL_X80
int op38(int n) { return checkword(n); }
#else
int z38(int n, int size) { return pcheck(n, size); }
#endif
