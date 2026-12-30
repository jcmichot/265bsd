/* Extended argv startup shared by BRK and X80. Reserve stack space in the
 * linker script. Grow strings down and pointers up in the remaining gap. */
extern char _BSS_RUN__[], _BSS_SIZE__[];
#ifndef ARG_END
#ifdef X80_ARGS
#define ARG_END 0xc000
#else
#define ARG_END 0x9b80
#endif
#endif
static char **words;
static char *top;
static unsigned arg_count;

#ifdef ARG_INODES
extern void argument_inode(unsigned index, u16 inode);
#endif
static u8 push_word(char *prefix, char *name)
{
    unsigned n = strlen(name) + 1;
    unsigned p = prefix ? strlen(prefix) + 1 : 0;
#ifdef FLAT_ARGS
    /* Legacy parsers consume one mutable, space-separated string. */
    if (top + n + p + (arg_count != 0) > (char *)ARG_END - 2) return 0;
    if (arg_count++) *top++ = ' ';
    if (prefix) {
        memcpy(top, prefix, p - 1);
        top += p - 1;
        *top++ = '/';
    }
    strcpy(top, name);
    top += n - 1;
#else
    if (top < (char *)(words + arg_count + 2) + n + p) return 0;
    top -= n + p;
    if (prefix) {
        memcpy(top, prefix, p - 1);
        top[p - 1] = '/';
    }
    strcpy(top + p, name);
#ifdef ARG_INODES
    argument_inode(arg_count, 0);
#endif
    words[arg_count++] = top;
#endif
    return 1;
}
static u8 match(char *p, char *s)
{
    char *star = 0, *retry = 0;
    while (*s) {
        if (*p == '*') { star = ++p; retry = s; }
        else if (*p == '?' || *p == *s) { ++p; ++s; }
        else if (star) { p = star; s = ++retry; }
        else return 0;
    }
    while (*p == '*') ++p;
    return !*p;
}
#ifndef X80_ARGS
extern void end_directory(void);
#endif
static u8 expand_word(char *arg)
{
    char *slash, *pattern, *path, record[17];
    unsigned before = arg_count;
#ifdef X80_ARGS
    u32 offset = 0;
    u16 dir;
    u8 at = 0, filled = 0;
#else
    u8 at = 0, filled = 0, descriptor;
#endif
    if (!((u8)*arg & 128)) return push_word(0, arg);
    *arg &= 127;
    slash = strrchr(arg, '/');
    if (slash) *slash = 0;
    pattern = slash ? slash + 1 : arg;
    path = slash ? (*arg ? arg : "/") : ".";
    if (strlen(path) > 47) return 0;
#ifdef X80_ARGS
    dir = vol->find(path);
    if (dir && !(vol->mode(dir) & DIR)) dir = 0;
#else
    strcpy(PATH, path);
    FD = 3;
    descriptor = openfd();
#endif
    record[16] = 0;
    for (;;) {
#ifdef X80_ARGS
        /* Reuse the empty output buffer until program() starts. */
        if (at == filled) {
            if (!dir) break;
            filled = vol->read(dir, offset, bytes, sizeof(bytes));
            if (!filled) break;
            if (filled > sizeof(bytes) || (filled & 15)) return 0;
            offset += filled;
            at = 0;
        }
        memcpy(record, bytes + at, 16);
        at += 16;
#else
        /* Startup owns DATA until program() begins. */
        if (at == filled) {
            if (descriptor == 255) break;
            FD = descriptor;
            COUNT = 128;
            filled = getfd();
            if (!filled) break;
            if (filled > 128 || (filled & 15)) return 0;

            at = 0;
        }
        memcpy(record, BUF + at, 16);
        at += 16;
#endif
        if (!(record[0] | record[1])) continue;
        if (record[2] == '.' && *pattern != '.') continue;
        if ((*pattern == '*' && !pattern[1]) || match(pattern, record + 2)) {
            if (!push_word(slash ? arg : 0, record + 2)) return 0;
#ifdef ARG_INODES
            if (dir <= 8192) argument_inode(arg_count - 1, *(u16 *)record);
#endif
        }
    }
#ifndef X80_ARGS
    if (descriptor != 255) { FD = descriptor; end_directory(); }
#endif
    if (slash) *slash = '/';
    return arg_count != before || push_word(0, arg);
}

static u8 unpack(char *program_name, char *p)
{
    char *start;
    words = (char **)(_BSS_RUN__ + (unsigned)_BSS_SIZE__);
    top = (char *)ARG_END;
    if ((char *)words >= top) return 0;
    arg_count = 0;
#ifdef FLAT_ARGS
    top = (char *)words;
    *top = 0;
#else
    if (!push_word(0, program_name)) return 0;
#endif
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        start = p;
        while (*p && *p != ' ') ++p;
        if (*p) *p++ = 0;
        if (!expand_word(start)) return 0;
    }
#ifndef FLAT_ARGS
    words[arg_count] = 0;
#endif
    return 1;
}
