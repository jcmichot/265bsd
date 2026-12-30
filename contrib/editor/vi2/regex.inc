/* A bounded, iterative byte matcher. No recursion on the 65C02 stack.
 * Each star keeps its lower bound and the position of its next retry. */
typedef struct {
    Position low, high;
    u8 next;
} Retry;
/* Backtracking state is private to the loaded regex overlay. */
static Retry retries[8] __attribute__((section(".regexdata")));
static Position matched;
static u8 literal;

static RE u8 atomEnd(u8 i) {
    if (pattern[i] == '\\')
        return i + 2;
    if (pattern[i] == '[') {
        do
            ++i;
        while (i < plen && pattern[i] != ']');
    }
    return i + 1;
}
static RE u8 prepare(void) {
    u8 i = 0, stars = 0;
    literal = 1;
    while (i < plen) {
        char c = pattern[i];
        if (c == '*')
            return 0;
        if (c == '.' || c == '[' || c == '\\' || c == '^' || c == '$')
            literal = 0;
        i = atomEnd(i);
        if (i > plen)
            return 0;
        if (i < plen && pattern[i] == '*') {
            if (++stars > 8 || c == '^' || c == '$')
                return 0;
            literal = 0;
            i++;
        }
    }
    return plen;
}
static RE u8 accepts(u8 i, u8 c) {
    u8 op = pattern[i++];
    if (c == 10)
        return 0;
    if (op == '.')
        return 1;
    if (op == '\\')
        return pattern[i] == c;
    if (op != '[')
        return op == c;
    u8 neg = pattern[i] == '^';
    i += neg;
    while (pattern[i] != ']') {
        u8 a = pattern[i++], b = a;
        if (pattern[i] == '-' && pattern[i + 1] != ']') {
            b = pattern[i + 1];
            i += 2;
        }
        if (c >= a && c <= b)
            return !neg;
    }
    return neg;
}
static RE u8 matchAt(Position p) {
    u8 i = 0, d = 0;
    Position q = p;
    if (literal) {
        if (length - p < plen)
            return 0;
        while (i < plen) {
            if (get(p + i) != pattern[i])
                return 0;
            i++;
        }
        matched = plen;
        return 1;
    }
    if (pattern[0] == '^') {
        if (p && get(p - 1) != 10)
            return 0;
        i++;
    }
    for (;;) {
        if (i == plen) {
            matched = q - p;
            return 1;
        }
        if (pattern[i] == '$' && i + 1 == plen) {
            if (q == length || get(q) == 10) {
                matched = q - p;
                return 1;
            }
        } else {
            u8 j = atomEnd(i);
            if (j < plen && pattern[j] == '*') {
                Retry *r = &retries[d++];
                r->low = q;
                while (q < length && accepts(i, get(q)))
                    q++;
                r->high = q;
                i = r->next = j + 1;
                continue;
            }
            if (q < length && accepts(i, get(q))) {
                i = j;
                q++;
                continue;
            }
        }
        while (d && retries[d - 1].low == retries[d - 1].high)
            d--;
        if (!d)
            return 0;
        q = --retries[d - 1].high;
        i = retries[d - 1].next;
    }
}
static RE void search(u16 count) {
    if (!prepare()) {
        status = "Pattern";
        return;
    }
    Position p = point;
    while (p < length && !BOX->error) {
        if (matchAt(++p) && !--count) {
            point = p;
            return;
        }
    }
    status = "Not found";
}
/* First pass checks capacity. Inserted bytes are never scanned again. */
static RE void substitute(void) {
    char sep = *arg++, *value;
    u8 n = 0, g;
    if (!sep)
        return;
    plen = 0;
    while (*arg && *arg != sep && plen < 47)
        pattern[plen++] = *arg++;
    if (*arg++ != sep || !prepare())
        return;
    value = arg;
    while (*arg && *arg != sep) {
        n++;
        arg++;
    }
    if (*arg)
        arg++;
    g = *arg == 'g';
    if (g)
        arg++;
    while (*arg == ' ')
        arg++;
    if (*arg)
        return;
    for (u8 pass = 0; pass < 2; pass++) {
        Position pos = rangeStart, stop = rangeEnd, space = MAXTEXT - length;
        status = "Not found";
        while (pos <= stop && !BOX->error) {
            if (!matchAt(pos)) {
                pos++;
                continue;
            }
            if (pass) {
                undoCode = 0;
                removeText(pos, matched);
                point = pos;
                insert(value, n);
                stop = stop - matched + n;
                pos += n;
            } else {
                if (n > matched) {
                    if (space < n - matched) {
                        status = "Full";
                        return;
                    }
                    space -= n - matched;
                } else
                    space += matched - n;
                pos += matched;
            }
            status = "Replaced";
            if (!g || pattern[0] == '^')
                pos = eol(pos) + 1;
            else if (!matched)
                pos++;
        }
    }
}
