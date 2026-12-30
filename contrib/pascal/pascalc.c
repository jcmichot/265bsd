/* Compile typed set and real operations to calls before the integer
 * grammar. The expression buffer belongs to one statement only. */
#define PASS_MESSAGE "CALC OK"
#include "scan.h"
enum { ORD, SETS, REALNUM, BOOLVAL, LONGNUM, SINGLE };
static int wide, wideint;
static unsigned char assigned[48];

static char names[48][16], group[16][16];
#ifdef PASCAL_X80
#include "fastalloc.h"
static char *buf;
static unsigned capacity;
#else
static char buf[16384];
#define capacity sizeof(buf)
#endif
static int kinds[48], nn, ng, len, deep;
static int kind(const char *id)
{
    int i;
    if (!strcmp(id, "longint") || !strcmp(id, "integer32") ||
        (wideint && !strcmp(id, "integer")))
        return LONGNUM;
    if (!strcmp(id, "single"))
        return SINGLE;
    if (!strcmp(id, "double"))
        return REALNUM;
    if (!strcmp(id, "real"))
        return REALNUM;
    if (!strcmp(id, "set"))
        return SETS;
    for (i = nn - 1; i >= 0; i--)
        if (!strcmp(names[i], id))
            return kinds[i];
    return 0;
}
static void remember(const char *id, int t)
{
    if (nn == 48)
        error("extended type names");
    strcpy(names[nn], id);
    kinds[nn++] = t;
}
static void insert(int at, const char *s)
{
    int n = strlen(s);
    if (n + len >= capacity - 1)
        error("calculation too long");
    memmove(buf + at + n, buf + at, len - at + 1);
    memcpy(buf + at, s, n);
    len += n;
}
static void add(const char *s) { insert(len, s); }
static void wrap(int from, const char *s)
{
    insert(from, s);
    add(")");
}
static void part(void)
{
    if (!*token)
        error("expression");
    add(token);
    add(" ");
    next();
}
static const char *func[] = {"sqrt",  "sqr",   "sin", "cos", "arctan", "exp",  "ln", "abs",
                             "round", "trunc", "ord", "chr", "succ",   "pred", "odd"};
static const char *fncode[] = {"zzf50(", "zzf51(", "zzf52(", "zzf53(", "zzf54(",
                               "zzf55(", "zzf56(", "zzf57(", "zzf58(", "zzf59(",
                               "zzf0(",  "zzc0(",  "zzf31(", "zzf32(", "zzb33("};
/* A user declaration such as function odd in mutual.p must keep its
 * own body, even if it happens to return the same values as the builtin. */
static unsigned char overridden[15];
static int functionid(void)
{
    int i;
    for (i = 0; i < 15; i++)
        if (!overridden[i] && eq(func[i]))
            return i;
    return -1;
}
static int wideid(void)
{
    int i;
    for (i = nn - 1; i >= 0; i--)
        if (eq(names[i]))
            return i;
    error("unknown numeric variable");
    return 0;
}
static void addnum(int n)
{
    char digits[7];
    int i = 6;
    digits[i] = 0;
    do {
        digits[--i] = 48 + n % 10;
        n /= 10;
    } while (n);
    add(digits + i);
}
static int expr(int min);
static int atom(void)
{
    int t = 0, i, j, from = len, fn;
    if (eq("-") || eq("+") || eq("not")) {
        part();
        return expr(5);
    }
    if (eq("(")) {
        part();
        t = expr(1);
        need(")");
        add(")");
        return t;
    }
    if (eq("[")) {
        next();
        add("0");
        while (!eq("]")) {
            add(",");
            i = len;
            expr(1);
            if (eq("..")) {
                next();
                add(",");
                expr(1);
                wrap(i, "zzf21(");
            } else
                wrap(i, "zzf20(");
            wrap(from, "zzf22(");
            if (!eq(","))
                break;
            next();
        }
        need("]");
        return SETS;
    }
    if (digit(*token) || eq("maxint")) {
        if (wide && (eq("maxint") || strlen(token) > 4)) {
            char *q = eq("maxint") ? "2147483647" : token;
            j = strlen(q);
            if (j > 10 || (j == 10 && strcmp(q, "2147483647") > 0))
                error("integer overflow");
            add("zzf66(");
            if (j > 8) {
                add("zzf66(");
                for (i = 0; i < j - 8; i++) {
                    char a[2];
                    a[0] = q[i];
                    a[1] = 0;
                    add(a);
                }
                add(",");
            }
            for (i = j > 8 ? j - 8 : 0; i < j - 4; i++) {
                char a[2];
                a[0] = q[i];
                a[1] = 0;
                add(a);
            }
            if (j > 8)
                add(")");
            add(",");
            add(q + j - 4);
            add(")");
            next();
            return LONGNUM;
        }
        part();
        if (!eq(".")) {
            if (wideint) {
                wrap(from, "zzf65(");
                return LONGNUM;
            }
            return ORD;
        }
        next();
        if (!digit(*token) || strlen(token) > 4)
            error("real fraction");
        j = strlen(token);
        add(",");
        i = len;
        part();
        add(",");
        add(j == 1 ? "10" : j == 2 ? "100" : j == 3 ? "1000" : "10000");
        wrap(i, "zzf42(");
        wrap(from, "zzf41(");
        return REALNUM;
    }
    if (!alpha(*token) && *token != 39)
        error("operand");
    t = kind(token);
    if (wide && (t == REALNUM || t == LONGNUM || t == SINGLE)) {
        add(t == LONGNUM ? "zzf60(" : "zzf62(");
        i = wideid();
        if (!assigned[i])
            error("unassigned numeric variable");
        addnum(i);
        add(")");
        next();
        return t == LONGNUM ? LONGNUM : REALNUM;
    }
    fn = functionid();
    if (fn >= 0) {
        next();
        need("(");
        i = len;
        t = expr(1);
        need(")");
        if ((fn == 1 || fn == 7) && !t) {
            wrap(i, fn == 1 ? "zzf34(" : "zzf35(");
            return ORD;
        }
        if (fn < 10 && !t)
            wrap(i, "zzf43(");
        wrap(from, fncode[fn]);
        return fn < 8 ? REALNUM : ORD;
    }
    part();
    while (eq("(") || eq("[")) {
        part();
        for (;;) {
            expr(1);
            if (!eq(","))
                break;
            part();
        }
        if (!eq(")") && !eq("]"))
            error("argument");
        part();
    }
    return t;
}
static const char *operators[] = {
    "+", "-", "*", "/", "in", "=", "<>", "<=", ">=", "<", ">", "and", "or", "div", "mod"};
static const char *setcode[] = {"zzf22(", "zzf23(", "zzf24(", "",      "zzb25(",
                                "",       "",       "zzb26(", "zzb27("};
static const char *realcode[] = {"zzf44(", "zzf45(", "zzf46(", "zzf47("};
static int expr(int min)
{
    int from = len, t, p, op, rhs, right;
    if (++deep > 12)
        error("calculation nesting");
    t = atom();
    for (;;) {
        for (op = 0; op < 15; op++)
            if (eq(operators[op]))
                break;
        if (op == 15)
            break;
        p = op == 11 || op >= 13 || op == 2 || op == 3 ? 4 : op < 2 || op == 12 ? 3 : 2;
        if (p < min)
            break;
        next();
        rhs = len;
        right = expr(p + 1);
        if (t == SETS || right == SETS) {
            if (op > 8 || op == 3 || (op == 4 ? t != ORD : t != SETS) || right != SETS)
                error("set operands");
            if (op == 5 || op == 6) {
                insert(rhs, ",");
                wrap(from, op == 5 ? "zzb28(" : "zzb29(");
            } else {
                insert(rhs, ",");
                wrap(from, setcode[op]);
            }
            t = op >= 4 ? BOOLVAL : SETS;
        } else if (t == REALNUM || right == REALNUM || op == 3) {
            if (op > 10 || op == 4)
                error("real operands");
            if (!right)
                wrap(rhs, "zzf43(");
            if (!t) {
                insert(rhs, ")");
                insert(from, "zzf43(");
                rhs += 7;
            }
            if (op < 4) {
                insert(rhs, ",");
                wrap(from, realcode[op]);
                t = REALNUM;
            } else {
                insert(rhs, operators[op]);
                t = BOOLVAL;
            }
        } else {
            if (op == 4)
                error("set expected");
            insert(rhs, " ");
            insert(rhs, operators[op]);
            insert(rhs, " ");
            t = op >= 5 && op <= 12 ? BOOLVAL
                                    : (t == LONGNUM || right == LONGNUM ? LONGNUM : ORD);
        }
    }
    deep--;
    return t;
}
static int calc(void)
{
    len = 0;
    buf[0] = 0;
    return expr(1);
}
static void writing(void)
{
    int nl = eq("writeln"), t;
    next();
    emit("begin");
    if (eq("(")) {
        next();
        for (;;) {
            t = calc();
            if (t == LONGNUM) {
                emit("zzp64(");
                emit(buf);
                emit(",");
                if (eq(":")) {
                    next();
                    copy();
                } else
                    emit("0");
                emit(") ;");
            } else if (t == REALNUM) {
                emit("zzp40 (");
                emit(buf);
                emit(",");
                if (eq(":")) {
                    next();
                    copy();
                    emit("* 10 +");
                    if (eq(":")) {
                        next();
                        copy();
                    } else
                        emit("3");
                } else
                    emit("3");
                emit(") ;");
            } else {
                emit("write (");
                emit(buf);
                if (eq(":")) {
                    copy();
                    copy();
                }
                emit(") ;");
            }
            if (!eq(","))
                break;
            next();
        }
        need(")");
    }
    if (nl)
        emit("writeln ;");
    emit("end");
}
static void process(void)
{
    int plain = 0, compact = 0, namesSeen = 0;
    int small = 0, explicitwide = 0, target = 0, heading = 0, active = 0, body = 0, t = 0, i, k,
        recordDepth = 0, wasnum = 0;
    (void)num;
#ifdef PASCAL_X80
    /* No further allocations in this pass. Use the remaining X80 window. */
    fastinit();
    capacity = 0xc000u - fastmark();
    buf = fastalloc(capacity);
    if (!buf || capacity < 2)
        error("expression storage");
#endif
    while (*token) {
        if (token[0] == 122 && token[1] == 122)
            error("reserved zz prefix");
        i = functionid();
        if (eq("begin"))
            namesSeen = -32767;
        if (alpha(*token) && ++namesSeen > 48)
            compact = 1;
        if (eq("integer"))
            plain = 1;
        if (eq("type") || eq("const") || eq("boolean") || eq("char") || eq("read") ||
            eq("readln") || eq("label") || eq("goto") || eq("real") || i >= 0)
            compact = 1;
        if (eq("single") || eq("double") || eq("longint") || eq("integer32"))
            explicitwide = 1;
        if (eq("maxint") ||
            (digit(*token) &&
             (strlen(token) > 5 || (strlen(token) == 5 && strcmp(token, "32767") > 0))))
            wideint = 1;
        if (eq("array") || eq("procedure") || eq("function") || eq("set") || eq("file") ||
            eq("record") || eq("for") || eq("case") || (i >= 2 && i <= 7))
            small = 1;
        if (heading && i >= 0)
            overridden[i] = 1;
        heading = eq("function") || eq("procedure");
        if ((wasnum && eq(".")) || eq("set") || eq("in") || eq("real") || eq("/") ||
            functionid() >= 0)
            active = 1;
        wasnum = digit(*token);
        next();
    }
    if (plain && !compact && !small)
        wideint = 1;
    if (small)
        wideint = 0;
    if (explicitwide || wideint)
        active = 1;
    wide = active && !small;
    if (explicitwide && small)
        error("wide scalar context");
    input.offset = input.cursor = input.count = 0;
    ch = 0;
    line = 1;
    advance();
    next();
    if (!active) {
        while (*token)
            copy();
        return;
    }
    while (*token) {
        if (eq("record"))
            recordDepth++;
        if (recordDepth) {
            if (eq("end"))
                recordDepth--;
            copy();
            continue;
        }
        if (eq("begin") || eq("case")) {
            body++;
            copy();
            continue;
        }
        if (eq("end")) {
            body--;
            copy();
            continue;
        }
        if (!body) {
            if (eq("var") || eq("type") || eq(";") || eq("(")) {
                ng = 0;
                copy();
                continue;
            }
            if (eq(":") || eq("=")) {
                copy();
                k = kind(token);
                if (k) {
                    for (i = 0; i < ng; i++)
                        remember(group[i], k);
                    if (eq("set")) {
                        next();
                        need("of");
                        while (!eq(";")) {
                            if (!*token)
                                error("set type");
                            next();
                        }
                    } else
                        next();
                    emit("integer");
                }
                ng = 0;
                continue;
            }
            if (alpha(*token) && ng < 16)
                strcpy(group[ng++], token);
            copy();
            continue;
        }
        if (wide && (eq("read") || eq("readln"))) {
            next();
            need("(");
            if (kind(token) != REALNUM)
                error("real input expected");
            emit("zzp67(");
            i = wideid();
            assigned[i] = 1;
            num(i);
            emit(")");
            next();
            need(")");
            continue;
        }
        if (eq("write") || eq("writeln")) {
            writing();
            continue;
        }
        if (eq("if") || eq("while") || eq("until")) {
            copy();
            calc();
            emit(buf);
            continue;
        }
        if (wide && alpha(*token) &&
            (kind(token) == REALNUM || kind(token) == SINGLE || kind(token) == LONGNUM)) {
            target = wideid();
            t = kind(token);
            next();
            need(":=");
            k = calc();
            assigned[target] = 1;
            if (k == BOOLVAL || k == SETS)
                error("numeric value expected");
            if (t == LONGNUM && k == REALNUM)
                error("real to integer");
            emit(t == LONGNUM ? "zzp61(" : "zzp63(");
            num(target);
            emit(",");
            if (t == SINGLE)
                emit("zzf68(");
            emit(buf);
            if (t == SINGLE)
                emit(")");
            emit(")");
            continue;
        }
        if (eq(":=")) {
            copy();
            k = calc();
            if (t == REALNUM && !k)
                wrap(0, "zzf43(");
            else if (t != k && (k == REALNUM || k == SETS || t == SETS))
                error("assignment type");
            if (t == SETS) {
                emit("zzf30(");
                num(target);
                emit(",");
            }
            emit(buf);
            if (t == SETS)
                emit(")");
            continue;
        }
        if (alpha(*token)) {
            t = kind(token);
            if (t == SETS) {
                for (target = nn - 1; target >= 0; target--)
                    if (eq(names[target]))
                        break;
            }
        }
        copy();
    }
}
