/* Exercise the ANSI type, record and frame passes. */
typedef struct item { int value; int extra; } Item;
int main(void)
{
    Item pair;
    pair.value = 36;
    pair.extra = 6;
    if (pair.value + pair.extra == 42) puts80("ANSI42");
    return 0;
}
