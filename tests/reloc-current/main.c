/* Both function and data pointers must survive a non-page-aligned move. */
static unsigned char scratch[301];
static unsigned char counter = 7;
static unsigned char *ptr = scratch + 298;
static unsigned char twice(unsigned char n) { return n+n; }
static unsigned char (*callback)(unsigned char) = twice;
unsigned char check(void)
{
    unsigned i;
    for (i=0; i<sizeof(scratch); ++i)
        if (scratch[i]) return 0;
    *ptr = callback(counter);
    return scratch[298]==14;
}
