/*
 * The Apple2js probe times these nine JSRs and checks A/X, SP and the
 * destination bytes immediately after each RTS. No checks, setup or
 * printing are included in the measured function intervals.
 */
char dst[96];

main()
{
    char *s, *tail;

    s = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";
    tail = "abcdefghijklmnopqrstuvwxyz678901";
    strlen(s);
    strcpy(dst, s);
    strcat(dst, tail);
    strcmp(dst, "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345abcdefghijklmnopqrstuvwxyz678902");
    strncpy(dst, s, 40);
    strncat(dst, tail, 24);
    strncmp(dst, "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345abcdefghijklmnopqrstuvwx!", 56);
    abs(-12345);
    atoi("    -12345x");
    puts("V7 PASS");
    return 0;
}
