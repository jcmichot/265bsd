/* The ordinary cursor has one active row. A visual range spans whole
 * lines, individual characters, or byte columns in a rectangle. */
static Position lo, hi, left, right, first, last;
static u8 selecting, typing, priorRow;
static Position rows[LINES + 1];

static void bounds(void) {
    Position col = point - start, other = mark - bol(mark);
    lo = point;
    hi = mark;
    if (lo > hi) {
        lo = mark;
        hi = point;
    }
    first = bol(lo);
    last = bol(hi);
    left = col;
    right = other;
    if (col > other) {
        left = other;
        right = col;
    }
    ++right;
    if (selecting == 'V') {
        lo = first;
        hi = eol(hi);
    }
    if (hi < length)
        ++hi;
}
static Position drawRow(u8 row, Position p) {
    Position base = p;
    u8 x = 0, highlight;
    blank();
    if (p > length)
        ROW[0] = 254;
    else {
        if (base == start && point - base > 75)
            p = point - 75;
        while (x < 80) {
            u8 c = p == length ? 10 : get(p), stop = c == 10;
            highlight = p == point;
            if (selecting == 22) {
                if (base >= first && base <= last && p - base >= left && p - base < right)
                    highlight = 1;
            } else if (selecting && p >= lo && p < hi)
                highlight = 1;
            if (c < 32 || c > 126)
                c = ' ';
            ROW[x++] = highlight ? inverse(c) : c | 128;
            if (stop)
                break;
            p++;
        }
        p = eol(p) + 1;
    }
    show(row);
    return p;
}
static void display(void) {
    Position p;
    u8 i, y;
    focus();
    if (selecting) {
        bounds();
        redraw = 1;
    }
    if (start < top || start >= rows[LINES]) {
        top = start;
        redraw = 1;
    }
    if (!redraw) {
        for (y = 0; y < LINES && rows[y] != start; y++) {
        }
        if (y == LINES)
            redraw = 1;
        else {
            Position delta = end + 1 - rows[y + 1];
            if (delta)
                for (i = y + 1; i <= LINES; i++)
                    rows[i] += delta;
            if (y != priorRow)
                drawRow(priorRow, rows[priorRow]);
            drawRow(y, start);
        }
    }
    if (redraw) {
        if (top && get(top - 1) != 10)
            top = start;
        p = top;
        y = 0;
        for (i = 0; i < LINES; i++) {
            rows[i] = p;
            if (p == start)
                y = i;
            p = drawRow(i, p);
        }
        rows[LINES] = p;
        if (start >= p) {
            top = start;
            display();
            return;
        }
        redraw = 0;
    }
    priorRow = y;
    label(22,
          typing             ? "-- INSERT --"
          : selecting == 22  ? "-- VISUAL BLOCK --"
          : selecting == 'V' ? "-- VISUAL LINE --"
          : selecting        ? "-- VISUAL --"
          : dirty            ? "[+]"
                             : filename,
          1);
    if (status) {
        label(MESSAGE, status, 0);
        status = 0;
    }
}
