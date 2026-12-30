/* Named records use the existing paged array ABI. Variant alternatives
 * start at a common word offset. Only scalar fields occupy one word. */
#define PASS_MESSAGE "DATA OK"
#include "scan.h"
typedef struct {
    char name[16], target[16];
    int size, ptr, bounded, low, high;
} Layout;
typedef struct {
    char name[16];
    int owner, slot;
} Field;
typedef struct {
    char name[16];
    int layout;
} Variable;
static Layout types[18];
static Field fields[48];
static Variable vars[48];
static int nt, nf, nv, withvar = -1, withlevel, block, heap;
static void name(char *dst)
{
    if (!alpha(*token))
        error("identifier expected");
    strcpy(dst, token);
}
static int layout(const char *s)
{
    int i;
    for (i = 1; i <= nt; i++)
        if (!strcmp(types[i].name, s))
            return i;
    return 0;
}
static int variable(void)
{
    int i;
    for (i = nv - 1; i >= 0; i--)
        if (eq(vars[i].name))
            return i;
    return -1;
}
static int field(int t)
{
    int i;
    for (i = 0; i < nf; i++)
        if (fields[i].owner == t && eq(fields[i].name))
            return fields[i].slot;
    return 0;
}
static void addfield(int t, int pos)
{
    if (nf == 48 || field(t))
        error("record field");
    name(fields[nf].name);
    fields[nf].owner = t;
    fields[nf++].slot = pos;
    next();
}
static int members(int t, int off, int variant)
{
    int high, sz;
    while (!eq("end") && !eq(")")) {
        if (eq("case")) {
            if (variant)
                error("nested variants");
            next();
            {
                char tag[16];
                name(tag);
                next();
                if (eq(":")) {
                    if (nf == 48)
                        error("field limit");
                    strcpy(fields[nf].name, tag);
                    fields[nf].owner = t;
                    fields[nf++].slot = ++off;
                    next();
                    next();
                }
            }
            need("of");
            high = off;
            while (!eq("end")) {
                while (!eq(":")) {
                    if (!*token)
                        error("variant label");
                    next();
                }
                next();
                need("(");
                sz = members(t, off, 1);
                need(")");
                if (sz > high)
                    high = sz;
                if (eq(";"))
                    next();
            }
            return high;
        }
        for (;;) {
            addfield(t, ++off);
            if (!eq(","))
                break;
            next();
        }
        need(":");
        if (!alpha(*token))
            error("scalar field");
        next();
        if (eq(";"))
            next();
        else if (!eq("end") && !eq(")"))
            error("field separator");
    }
    return off;
}
static int special(void)
{
    return eq("var") || eq("type") || eq("const") || eq("procedure") || eq("function") ||
           eq("begin") || eq("label");
}
static void bounds(const char *id, int low, int high)
{
    Layout *r;
    if (nt == 17 || high < low)
        error("subrange bounds");
    r = types + (++nt);
    strcpy(r->name, id);
    r->bounded = 1;
    r->low = low;
    r->high = high;
}
static void signednum(int n)
{
    if (n < 0) {
        emit("-");
        n = -n;
    }
    num(n);
}
static void accessvar(int i, int implicit);
static void checked(int v)
{
    Layout *r = types + vars[v].layout;
    copy();
    if (!eq(":="))
        return;
    copy();
    emit("zzf36 ( zzf37 (");
    while (*token && !eq(";") && !eq("end") && !eq("else") && !eq("until") && !eq("to") &&
           !eq("downto")) {
        int i = variable();
        if (i >= 0 && !types[vars[i].layout].bounded)
            accessvar(i, 0);
        else
            copy();
    }
    emit(",");
    signednum(r->low);
    emit(") ,");
    signednum(r->high);
    emit(")");
}
static void typepart(void)
{
    int i;
    if (!eq("array")) {
        copy();
        return;
    }
    copy();
    need("[");
    emit("[");
    i = layout(token);
    if (i && types[i].bounded) {
        signednum(types[i].low);
        emit("..");
        signednum(types[i].high);
        next();
    }
}
static void typedefs(void)
{
    char id[16], lo[16];
    int i, n, neg, low;
    next();
    while (*token && !special()) {
        name(id);
        next();
        need("=");
        if (eq("packed"))
            next();
        if (eq("(")) {
            next();
            n = 0;
            emit("const");
            for (;;) {
                copy();
                emit("=");
                num(n++);
                emit(";");
                if (!eq(","))
                    break;
                next();
            }
            need(")");
            bounds(id, 0, n - 1);
            emit("type");
            emit(id);
            emit("= integer ;");
        } else if (eq("record") || eq("^")) {
            if (nt == 17)
                error("layout limit");
            i = ++nt;
            strcpy(types[i].name, id);
            emit("type");
            emit(id);
            emit("=");
            if (eq("^")) {
                next();
                types[i].ptr = 1;
                name(types[i].target);
                next();
                emit("integer ;");
            } else {
                next();
                types[i].size = members(i, 0, 0);
                need("end");
                emit("array [ 1 ..");
                num(types[i].size);
                emit("] of integer ;");
            }
        } else {
            emit("type");
            emit(id);
            emit("=");
            neg = eq("-");
            if (neg)
                next();
            if (eq("array")) {
                typepart();
                while (!eq(";"))
                    copy();
                copy();
                continue;
            }
            if (strlen(token) > 15)
                error("type");
            strcpy(lo, token);
            next();
            if (eq("..")) {
                if (!digit(lo[0]))
                    error("numeric subrange expected");
                low = atoi(lo);
                if (neg)
                    low = -low;
                next();
                neg = eq("-");
                if (neg)
                    next();
                if (!digit(*token))
                    error("numeric subrange expected");
                n = atoi(token);
                bounds(id, low, neg ? -n : n);
                next();
                emit("integer");
            } else {
                emit(lo);
                while (!eq(";"))
                    copy();
            }
            emit(";");
        }
        need(";");
    }
}
static void variables(void)
{
    static char ids[16][16];
    int i, n, t;
    copy();
    while (*token && !special()) {
        n = 0;
        for (;;) {
            if (n == 16)
                error("variable group");
            name(ids[n++]);
            copy();
            if (!eq(","))
                break;
            copy();
        }
        need(":");
        emit(":");
        t = layout(token);
        if (t)
            for (i = 0; i < n; i++) {
                if (nv == 48)
                    error("record variables");
                strcpy(vars[nv].name, ids[i]);
                vars[nv++].layout = t;
            }
        while (!eq(";"))
            typepart();
        copy();
    }
}
static void accessvar(int i, int implicit)
{
    int t = vars[i].layout, ptr = types[t].ptr, k;
    if (!implicit)
        next();
    if (ptr && !implicit && !eq("^")) {
        emit(vars[i].name);
        return;
    }
    if (ptr) {
        if (!implicit)
            next();
        t = layout(types[t].target);
        emit("zzheap [ zzf3 (");
        emit(vars[i].name);
        emit(")");
    } else {
        emit(vars[i].name);
        emit("[");
    }
    if (t) {
        if (!implicit)
            need(".");
        k = field(t);
        if (!k)
            error("unknown field");
        if (ptr) {
            emit("+");
            num(k - 1);
        } else
            num(k);
        next();
    }
    emit("]");
}
static void process(void)
{
    int i, t, p, alloc;
    while (*token) {
        if (eq("^"))
            heap = 1;
        next();
    }
    input.offset = input.cursor = input.count = 0;
    ch = 0;
    line = 1;
    advance();
    next();
    while (*token && !eq(";"))
        copy();
    copy();
    if (heap)
        emit("var zzheap : array [0..32766] of integer ;");
    while (*token) {
        if (withlevel == -1 && (eq(";") || eq("else") || eq("end")))
            withvar = -1;
        if (eq("type"))
            typedefs();
        else if (eq("var") && !block)
            variables();
        else if (eq("procedure") || eq("function")) {
            while (!eq(";")) {
                if (eq("(")) {
                    while (!eq(")"))
                        copy();
                }
                copy();
            }
            copy();
        } else if (eq("begin") || eq("case")) {
            block++;
            copy();
        } else if (eq("end")) {
            if (block == withlevel)
                withvar = -1;
            block--;
            copy();
        } else if (eq("with")) {
            next();
            withvar = variable();
            if (withvar < 0)
                error("WITH variable");
            next();
            if (eq("^"))
                next();
            need("do");
            withlevel = eq("begin") ? block + 1 : -1;
        } else if (eq("nil")) {
            emit("0");
            next();
        } else if (eq("new") || eq("dispose")) {
            alloc = eq("new");
            next();
            need("(");
            i = variable();
            if (i < 0 || !types[vars[i].layout].ptr)
                error("pointer required");
            p = vars[i].layout;
            t = layout(types[p].target);
            if (alloc) {
                copy();
                emit(":= zzf1 (");
                num(t ? types[t].size : 1);
            } else {
                emit("zzp2 (");
                copy();
            }
            need(")");
            emit(")");
        } else if (block && withvar >= 0 &&
                   field(types[vars[withvar].layout].ptr
                             ? layout(types[vars[withvar].layout].target)
                             : vars[withvar].layout))
            accessvar(withvar, 1);
        else if (block && (i = variable()) >= 0) {
            if (types[vars[i].layout].bounded)
                checked(i);
            else
                accessvar(i, 0);
        } else
            copy();
    }
}
