/* Pascal WRITE leaves the newline to WRITELN. */
int ptext(s)
char *s;
{
    while (*s) {
        putchar(*s);
        s=s+1;
    }
    return 0;
}
