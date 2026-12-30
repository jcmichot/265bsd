/* Adapted from the command loop in x80/vi.c. Half-open logical ranges
 * are independent of page alignment and cursor direction. */
static u8 kind, needsLF;
static Position width;

static BLOCK void copyRange(u8 cut) {
    Position n = hi - lo;
    if (n > MAXCLIP) {
        status = "Register full";
        return;
    }
    regionTransfer(lo, n, 0, 0);
    clipped = n;
    kind = selecting;
    point = lo;
    needsLF = kind == 'V' && n && get(hi - 1) != 10;
    if (cut) {
        undoCode = 'd';
        undoAt = lo;
        removeText(lo, n);
    } else if (undoCode == 'd')
        undoCode = 0;
}
static void pasteSpan(Position off, Position n) {
    move(point);
    regionTransfer(gap, n, 1, off);
    gap += n;
    length += n;
    valid = 0;
    redraw = 1;
    changed();
}
/* Validate every row before editing. Cuts progress top to bottom,
 * so the next start must be recomputed after each deletion. */
static BLOCK void rectangle(u8 paste, u8 cut) {
    Position p, e, col, n, k, w;
    col = paste ? point - start : left;
    w = paste ? width : right - left;
    p = paste ? start : first;
    if (paste && clipped > MAXTEXT - length) {
        status = "Full";
        return;
    }
    n = 0;
    for (;;) {
        e = eol(p);
        if (col + (paste ? 0 : w) > e - p) {
            status = "Short row";
            return;
        }
        n += w;
        if (n > MAXCLIP) {
            status = "Register full";
            return;
        }
        if (paste ? n == clipped : p == last)
            break;
        if (e == length) {
            status = "Missing row";
            return;
        }
        p = e + 1;
    }
    undoCode = 0;
    if (!paste) {
        clipped = n;
        width = w;
        kind = 22;
    }
    p = paste ? start : first;
    for (k = 0; k < n && !BOX->error; k += w) {
        point = p + col;
        if (paste)
            pasteSpan(k, w);
        else {
            regionTransfer(point, w, 0, k);
            if (cut)
                removeText(point, w);
        }
        p = eol(p) + 1;
    }
    point = (paste ? start : first) + col;
}
static BLOCK void paste(u8 after) {
    if (!clipped)
        return;
    if (clipped > MAXTEXT - length) {
        status = "Full";
        return;
    }
    if (kind == 22) {
        if (after && point < end)
            point++;
        rectangle(1, 0);
        return;
    }
    if (kind == 'V')
        point = after ? end + (end < length) : start;
    else if (after && point < end)
        point++;
    /* Keep an unterminated final line separate from inserted lines. */
    u8 prefix = kind == 'V' && after && end == length && end > start;
    if (clipped + prefix + needsLF > MAXTEXT - length)
        return;
    undoAt = point;
    undoCode = 'i';
    undoLen = length;
    if (prefix)
        insert("\n", 1);
    pasteSpan(0, clipped);
    if (needsLF) {
        point = gap;
        insert("\n", 1);
        point = undoAt + prefix;
    }
}
#include "ex.inc"
static BLOCK void blockCommand(u8 c, u16 count) {
    switch (c) {
    case 'y':
    case 'd':
    case 'x':
        if (!selecting) {
            if (c == 'x') {
                if (point < end) {
                    lo = point;
                    hi = end - lo < count ? end : lo + count;
                    copyRange(1);
                }
                break;
            }
            if (key() != c)
                break;
            mark = point;
            while (--count && end + 1 < length) {
                point = end + 1;
                focus();
            }
            selecting = 'V';
            bounds();
        }
        if (selecting == 22)
            rectangle(0, c != 'y');
        else
            copyRange(c != 'y');
        selecting = 0;
        redraw = 1;
        break;
    case 'p':
    case 'P':
        if (!selecting)
            while (count--) {
                paste(c == 'p');
                focus();
            }
        break;
    case 'D':
    case 'C':
        if (!selecting) {
            lo = point;
            hi = end;
            copyRange(1);
            typing = c == 'C';
            if (typing)
                undoCode = 0;
        }
        break;
    case 'u':
        if (selecting)
            break;
        if (undoCode == 'i')
            removeText(undoAt, length - undoLen);
        if (undoCode == 'd') {
            point = undoAt;
            pasteSpan(0, clipped);
        }
        if (undoCode == 'r') {
            point = undoAt;
            put(point, oldByte);
            valid = 0;
            redraw = 1;
            changed();
        }
        undoCode = 0;
        break;
    }
}
static void motion(u8 c) {
    switch (c) {
    case 'h':
    case 8:
        if (point > start)
            point--;
        break;
    case 'l':
    case 21:
        if (point < end)
            point++;
        break;
    case 'j':
    case 10:
        vertical(1);
        break;
    case 'k':
    case 11:
        vertical(0);
        break;
    case 'w':
        while (point < length && get(point) > 32)
            point++;
        while (point < length && get(point) <= 32)
            point++;
        break;
    case 'b':
        while (point && get(point - 1) <= 32)
            point--;
        while (point && get(point - 1) > 32)
            point--;
        break;
    }
}
/* Use the Ex overlay so that paging does not reduce the resident cache.
 * Preserve the original column through short lines and stop at either end. */
static EX void pageMotion(u8 keyCode, u16 count) {
    Position column = point - start;
    u8 down = keyCode == 6;
    redraw = 1;
    while (count--) {
        u8 lines = LINES;
        while (lines--) {
            if (BOX->error || (down ? end == length : !start))
                goto done;
            vertical(down);
        }
    }
done:
    point = start + (column < end - start ? column : end - start);
    top = start;
}

static u8 command(u8 c) {
    Position p;
    if (typing) {
        if (c == 27 || c == 3) {
            typing = 0;
            if (point > start)
                point--;
        } else if (c == 8 || c == 127) {
            if (point) {
                if (point <= undoAt)
                    undoCode = 0;
                removeText(point - 1, 1);
            }
        } else if (c == 13 || c == 9 || c >= 32) {
            if (c == 13)
                c = 10;
            insert((char *)&c, 1);
        }
        return 1;
    }
    u16 count = 0;
    while (c >= '0' && c <= '9' && (count || c != '0')) {
        if (count > 6553 || (count == 6553 && c > '5')) {
            status = "Count";
            return 1;
        }
        count = count * 10 + c - '0';
        c = key();
    }
    if (count && (c == 'G' || c == 'g')) {
        if ((c == 'G' || key() == 'g') && module(2))
            jump(count);
        return 1;
    }
    if (!count)
        count = 1;
    if (c == 'h' || c == 'j' || c == 'k' || c == 'l' || c == 'w' || c == 'b') {
        while (count-- && !BOX->error)
            motion(c);
        return 1;
    }
    switch (c) {
    case 6: /* Ctrl-F */
    case 2: /* Ctrl-B */
        if (module(2))
            pageMotion(c, count);
        break;
    case 8:
    case 21:
    case 10:
    case 11:
        motion(c);
        break;
    case '0':
        point = start;
        break;
    case '$':
        point = end > start ? end - 1 : start;
        break;
    case 'G':
        point = bol(length ? length - 1 : 0);
        break;
    case 'g':
        if (key() == 'g')
            point = 0;
        break;
    case 'v':
    case 'V':
    case 22:
        if (!selecting)
            mark = point;
        else
            redraw = 1;
        selecting = selecting == c ? 0 : c;
        break;
    case 'y':
    case 'd':
    case 'x':
    case 'p':
    case 'P':
    case 'u':
    case 'D':
    case 'C':
        if (module(1))
            blockCommand(c, count);
        break;
    case 'i':
    case 'a':
    case 'A':
    case 'I':
    case 'o':
    case 'O':
        if (selecting) {
            if (c == 'o') {
                p = point;
                point = mark;
                mark = p;
            }
            break;
        }
        if (c == 'a' && point < end)
            point++;
        if (c == 'A')
            point = end;
        if (c == 'I')
            point = start;
        undoAt = point;
        undoLen = length;
        undoCode = 'i';
        if (c == 'o' || c == 'O') {
            point = c == 'o' ? end : start;
            p = point;
            insert("\n", 1);
            if (c == 'O')
                point = p;
        }
        typing = 1;
        break;
    case 'J':
        if (!selecting && end + 1 < length) {
            undoAt = end;
            oldByte = 10;
            undoCode = 'r';
            redraw = 1;
            put(end, ' ');
            point = end;
            valid = 0;
            changed();
        }
        break;
    case 'r':
        c = key();
        if (!selecting && c >= 32 && point < end) {
            undoAt = point;
            oldByte = get(point);
            undoCode = 'r';
            put(point, c);
            changed();
        }
        break;
    case '/':
    case 'n':
        if (c == '/' && module(2)) {
            plen = prompt("/", pattern);
            if (plen == MISS)
                plen = 0;
        }
        if (plen && module(3))
            search(count);
        break;
    case 'Z':
        if (key() == 'Z' && module(2)) {
            save();
            return dirty;
        }
        break;
    case ':':
        if (selecting)
            redraw = 1;
        selecting = 0;
        if (!module(2))
            return 1;
        c = ex();
        if (c == 2 && module(3))
            substitute();
        return c != 0;
    case 3:
    case 27:
        selecting = 0;
        redraw = 1;
        break;
    default:
        status = "Unknown";
    }
    return 1;
}
