/* Addresses use 24-bit arithmetic including the final unterminated line. */
static EX Position nth(Position n) {
    Position p = 0;
    if (!n)
        return length + 1;
    while (--n && p < length) {
        p = eol(p);
        if (p < length)
            p++;
    }
    return n || (p == length && length) ? length + 1 : p;
}
static EX void jump(Position n) {
    Position p = nth(n);
    if (p <= length)
        point = p;
    else
        status = "Bad address";
}
static char *arg;
static EX void spaces(void) {
    while (*arg == ' ')
        arg++;
}
static EX Position address(void) {
    Position n = 0;
    spaces();
    if (*arg == '.') {
        arg++;
        return start;
    }
    if (*arg == '$') {
        arg++;
        return bol(length ? length - 1 : 0);
    }
    while (*arg >= '0' && *arg <= '9') {
        if (n > 26214)
            return length + 1;
        n = n * 10 + *arg++ - '0';
    }
    return nth(n);
}
static Position rangeStart, rangeEnd;
#include "regex.inc"
static EX u8 ex(void) {
    u8 k = prompt(":", replacement);
    Position a = start, b = start;
    if (!k || k == MISS)
        return 1;
    arg = replacement;
    spaces();
    status = "Bad command";
    if (*arg == 'q') {
        if (!arg[1] && !dirty)
            return 0;
        if (arg[1] == '!' && !arg[2])
            return 0;
        status = "Use :q!";
        return 1;
    }
    if (*arg == 'w' || *arg == 'x') {
        char op = *arg++;
        if (op == 'w' && *arg == ' ') {
            u16 old = BOX->name;
            u8 modified = dirty;
            spaces();
            if (!*arg)
                return 1;
            BOX->name = (u16)arg;
            save();
            BOX->name = old;
            dirty = modified;
            return 1;
        }
        if (op == 'w' && *arg == 'q') {
            op = 'x';
            arg++;
        }
        if (*arg)
            return 1;
        dirty = 1;
        save();
        return op == 'w' || dirty;
    }
    if (*arg == '%') {
        a = 0;
        b = length;
        if (b && get(b - 1) == 10)
            b--;
        arg++;
    } else if (*arg != 's') {
        a = b = address();
        spaces();
        if (a > length)
            return 1;
        if (!*arg) {
            point = a;
            status = 0;
            return 1;
        }
        if (*arg == ',') {
            arg++;
            b = address();
            spaces();
        }
        if (b < a || b > length)
            return 1;
    }
    if (*arg++ == 's') {
        rangeStart = a;
        rangeEnd = eol(b);
        return 2;
    }
    return 1;
}
