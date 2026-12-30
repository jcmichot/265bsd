/* The ordinary cursor has one active row. A visual range spans whole
 * lines, individual characters, or byte columns in a rectangle. */
static Position lo, hi, left, right, first, last;
static u8 selecting, typing, priorRow;
static Position rows[LINES + 1];

/* Valid rows are a line index. Reuse it for motion inside the viewport. */
static void vertical(u8 down) {
    Position col = point - start;
    u8 i = priorRow;
    if (down) {
        if (end == length)
            return;
        start = end + 1;
        if (!redraw && i + 1 < LINES && rows[i + 1] == start)
            end = rows[i + 2] - 1;
        else
            end = eol(start);
    } else {
        if (!start)
            return;
        end = start - 1;
        if (!redraw && i && rows[i] == start)
            start = rows[i - 1];
        else
            start = bol(end);
    }
    point = start + col;
    if (point > end)
        point = end;
    valid = 1;
}
static BLOCK void bounds(void) {
    lo = point < mark ? point : mark;
    hi = point < mark ? mark : point;
    first = bol(lo);
    if (selecting == 22) {
        last = bol(hi);
        left = lo - first;
        right = hi - last;
        if (left > right) {
            Position t = left;
            left = right;
            right = t;
        }
        ++right;
    }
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
static u8 oldX;
static const char *oldMode;
static void cursorCell(u8 row, u8 x, Position pos, u8 cursor) {
    u8 c = pos == length ? 32 : get(pos);
    if (c < 32 || c > 126)
        c = 32;
    ROW[0] = x;
    ROW[1] = cursor ? inverse(c) : c | 128;
    show(128 | row);
}
static void display(void) {
    Position p;
    u8 i, y, x;
    focus();
    if (selecting) {
        if (module(1))
            bounds();
        else {
            selecting = 0;
            redraw = 1;
        }
        if (selecting == 22)
            redraw = 1;
    }
    /* A split at EOF creates a line beyond the old row index.
     * Rebuild that index before deciding whether to scroll. */
    if (start < top) {
        top = start;
        redraw = 1;
    }
    x = point - start > 75 ? 255 : point - start;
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
            if (selecting) {
                u8 from = y < priorRow ? y : priorRow;
                u8 to = y > priorRow ? y : priorRow;
                for (i = from; i <= to; i++)
                    drawRow(i, rows[i]);
            } else if (!refresh && !delta && oldX < 80 && x < 80 && !*(volatile u8 *)0xe062) {
                if (y != priorRow || oldX != x) {
                    cursorCell(priorRow, oldX, rows[priorRow] + oldX, 0);
                    cursorCell(y, x, point, 1);
                }
            } else {
                if (y != priorRow)
                    drawRow(priorRow, rows[priorRow]);
                drawRow(y, start);
            }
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
            /* Keep the preceding lines visible when crossing the bottom. */
            top = start == p ? rows[1] : start;
            display();
            return;
        }
        redraw = 0;
    }
    priorRow = y;
    oldX = x;
    refresh = 0;
    const char *mode = typing             ? "-- INSERT --"
                       : selecting == 22  ? "-- VISUAL BLOCK --"
                       : selecting == 'V' ? "-- VISUAL LINE --"
                       : selecting        ? "-- VISUAL --"
                       : dirty            ? "[+]"
                                          : filename;
    if (oldMode != mode) {
        oldMode = mode;
        label(22, mode, 1);
    }
    if (status) {
        label(MESSAGE, status, 0);
        status = 0;
    }
}
