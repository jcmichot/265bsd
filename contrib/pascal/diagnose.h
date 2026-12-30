/* Line markers travel with tokens and bound statements. */
static unsigned srcline = 1;
#ifndef LAST_PASS
static unsigned lastline;
#endif
static void diagnostic(const char *msg)
{
#ifdef PASCAL_X80
    outs("line ");
    os->decimal(srcline);
    outs(" ");
    puts80(msg);
#else
    fprintf(stderr, "line %u %s\n", srcline, msg);
#endif
}
#ifndef LAST_PASS
static int location(void)
{
    if (srcline == lastline)
        return 1;
    lastline = srcline;
    return out_byte(&dest, 255) && out_byte(&dest, srcline & 255) &&
           out_byte(&dest, srcline >> 8);
}
#endif
#ifndef FIRST_PASS
static int lexbyte(void)
{
    int c = in_byte(&input);
    if (c == 255) {
        c = in_byte(&input);
        srcline = c + ((unsigned)in_byte(&input) << 8);
        c = in_byte(&input);
    }
    return c;
}
#endif
