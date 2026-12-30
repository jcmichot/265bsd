/* Generate K&R C from lexically bound bodies. The display selects the
 * most recent activation at each level. VAR passes a scalar slot index. */
#include "passio.h"
#include "tokens.h"
#include "ir.h"
static PassInput input;
static PassOutput dest;
#define LAST_PASS
#include "diagnose.h"
#define DIAGNOSE() diagnostic("type or statement")
static char word[64];
static int profiled, need_refs, globals, tok, level, expr_depth, depth, routine, result_type,
    assigned, typ;
typedef struct {
    int kind, type, slot, dep, size, low, second, width;
    unsigned char arraytags[8];
} Ref;
static Ref cur;
static unsigned char ready[4096 / 8];
static int locks[11];
static int put_text(const char *s) { return out_bytes(&dest, s, strlen(s)); }
static int decimal(int value)
{
    char digits[6];
    int i = 0;
    do {
        digits[i++] = '0' + value % 10;
        value /= 10;
    } while (value);
    while (i)
        REQUIRE(out_byte(&dest, digits[--i]));
    return 1;
}
static int get16(void)
{
    int a = in_byte(&input);
    return a | ((unsigned)in_byte(&input) << 8);
}
/* Peek at the delimiter without consuming the next token payload. */
static int pending = -1;
static int peek_token(void)
{
    if (pending < 0)
        pending = lexbyte();
    return pending;
}
static int next_token(void)
{
    int i = 0, c;
    tok = peek_token();
    pending = -1;
    REQUIRE(tok >= 0 && tok <= BODY);
    cur.kind = tok;
    if (tok >= VALUE && tok <= CONSTANT) {
        cur.type = in_byte(&input);
        cur.slot = get16();
        if (tok == CONSTANT)
            return 1;
        cur.dep = in_byte(&input);
        if (tok >= ARRAY) {
            cur.size = get16();
            cur.low = get16();
            cur.second = get16();
            cur.width = get16();
            if (tok != ARRAY && cur.width) {
                REQUIRE(cur.size <= 8);
                for (i = 0; i < cur.size; i++)
                    if (cur.width & (1 << i))
                        cur.arraytags[i] = in_byte(&input);
            }
        }
    } else if (tok == T_YINT || tok == T_YSTRING) {
        do {
            c = in_byte(&input);
            REQUIRE(c >= 0 && i < 64);
            word[i++] = c;
        } while (c);
    }
    return 1;
}
static int take(int t) { return tok == t && next_token(); }
static int expression(void);
static int statement(void);
static int position(int dep, int slot)
{
    if (dep)
        REQUIRE(put_text("d[") && decimal(dep) && put_text("]+"));
    return decimal(slot);
}
static int index_of(Ref *v)
{
    if (v->kind == REF)
        REQUIRE(put_text("g["));
    REQUIRE(position(v->dep, v->slot));
    return v->kind != REF || put_text("]");
}
/* Only a standalone main body has no nested display or VAR aliases. */
static int direct, has_routines, loop_id;
static int small[12];
static int ident(Ref *v)
{
    if (direct)
        return put_text("q") && decimal(v->slot);
    return put_text("g[") && index_of(v) && put_text("]");
}
/* Literal bounds are already Pascal integers. Leave compound expressions
 * and signed limits to the normal expression parser. */
static int literal(void)
{
    int n = 0;
    char *p = word;
    if (tok != T_YINT)
        return -1;
    while (*p) {
        if (*p < '0' || *p > '9' || n > 3276 || (n == 3276 && *p > '7'))
            return -1;
        n = n * 10 + *p++ - '0';
    }
    return n;
}
static int available(Ref *v, int write)
{
    int i, n = v->slot;
    if (write) {
        for (i = 1; i <= level; i++)
            REQUIRE(locks[i] != 1 + n + 4096 * v->dep);
    }
    if (v->dep != depth || v->kind == ARRAY)
        return 1;
    REQUIRE(n >= 0 && n < 4096);
    if (write)
        ready[n >> 3] |= 1 << (n & 7);
    return ready[n >> 3] & (1 << (n & 7));
}
static int dimension(int low, int size)
{
    int n = literal();
    if (n >= 0 && (peek_token() == T_COMMA || peek_token() == T_RB) &&
        n >= low && (unsigned)n - (unsigned)low < (unsigned)size)
        return decimal(n - low) && next_token();
    return put_text("pcheck((") && expression() && typ == NUM && put_text(")-") &&
           decimal(low) && put_text(",") && decimal(size) && put_text(")");
}
static int reference(Ref *v, int store)
{
    REQUIRE(available(v, store));
    if (v->kind == REF) {
        need_refs = 1;
        return put_text(store ? "pset(" : "pget(") && index_of(v) &&
               put_text(store ? "," : ")");
    }
    if (v->kind != ARRAY)
        return ident(v) && tok != T_LB;
    if (direct && small[v->slot] > 0) {
        REQUIRE(store != 2 && take(T_LB) && ident(v) && put_text("[") &&
                dimension(v->low, v->size));
        if (v->width)
            REQUIRE(take(T_COMMA) && put_text("*") && decimal(v->width) &&
                    put_text("+") && dimension(v->second, v->width));
        REQUIRE(take(T_RB) && put_text("]"));
        if (store)
            v->kind = VALUE;
        return 1;
    }
    REQUIRE(take(T_LB) &&
            put_text(store == 2 ? "(-1-("
                     : store    ? "pstore("
                                : "pload(") &&
            ident(v) && put_text("+"));
    REQUIRE(dimension(v->low, v->size));
    if (v->width) {
        REQUIRE(take(T_COMMA) && put_text("*") && decimal(v->width));
        REQUIRE(put_text("+") && dimension(v->second, v->width));
    }
    return take(T_RB) && put_text(store == 2 ? "))" : store ? "," : ")");
}
static int call_sub(Ref *v)
{
    Ref arg;
    int n = 0, t;
    if (v->slot >= 30000) {
        int op = v->slot - 30000;
        REQUIRE(take(T_LP));
        if (op == 80)
            profiled = 1;
        if (op >= 98) {
            REQUIRE(tok == T_YINT && put_text(op == 98 ? "l" : "goto l") && put_text(word));
            return next_token() && take(T_RP) && put_text(op == 98 ? ":" : "");
        }
        if (op)
            REQUIRE(put_text("z") && decimal(op));
        REQUIRE(put_text("(") && expression());
        if (tok == T_COMMA)
            REQUIRE(next_token() && put_text(",") && expression());
        return take(T_RP) && put_text(")");
    }
    REQUIRE(put_text("v") && decimal(v->slot) && put_text("("));
    if (tok == T_LP) {
        REQUIRE(next_token());
        for (;;) {
            REQUIRE(n < v->size);
            t = ((unsigned)v->low >> (2 * n)) & 3;
            if (v->width & (1 << n)) {
                REQUIRE(tok == ARRAY && cur.type == v->arraytags[n] && ident(&cur) &&
                        next_token());
            } else if (v->second & (1 << n)) {
                REQUIRE((cur.type & 3) == t);
                if (tok == ARRAY) {
                    arg = cur;
                    REQUIRE(next_token() && reference(&arg, 2));
                } else {
                    REQUIRE((tok == VALUE || tok == REF) && available(&cur, 1));
                    REQUIRE(index_of(&cur) && next_token());
                }
            } else
                REQUIRE(expression() && typ == t);
            n++;
            if (tok != T_COMMA)
                break;
            REQUIRE(next_token() && put_text(","));
        }
        REQUIRE(take(T_RP));
    }
    return n == v->size && put_text(")");
}
static int factor(void)
{
    Ref v;
    int n;
    typ = NUM;
    if (tok == T_YINT)
        return put_text(word) && next_token();
    if (tok == T_YSTRING) {
        typ = CHARACT;
        return word[0] && !word[1] && decimal(word[0]) && next_token();
    }
    if (tok == CONSTANT) {
        n = (short)cur.slot;
        typ = cur.type;
        if (n < 0)
            REQUIRE(put_text(" - "));
        return decimal(n < 0 ? -n : n) && next_token();
    }
    if (tok == T_YNOT) {
        REQUIRE(++expr_depth <= 8 && next_token() && put_text("!(") && factor() &&
                typ == LOGIC);
        expr_depth--;
        return put_text(")");
    }
    if (tok == T_LP)
        return next_token() && put_text("(") && expression() && take(T_RP) && put_text(")");
    REQUIRE(tok == FUNC || tok == ARRAY || tok == VALUE || tok == REF);
    v = cur;
    REQUIRE(next_token());
    if (v.kind == FUNC)
        REQUIRE(call_sub(&v));
    else
        REQUIRE(reference(&v, 0));
    typ = v.type & 3;
    return 1;
}
static int sum_expr(void)
{
    int op, sign = tok == T_MINUS || tok == T_PLUS;
    if (sign)
        REQUIRE(put_text(tok == T_MINUS ? " - " : " + ") && next_token());
    REQUIRE(factor() && (!sign || typ == NUM));
    while (tok == T_YDIV || tok == T_YMOD || tok == T_STAR || tok == T_PLUS || tok == T_MINUS ||
           tok == T_YAND || tok == T_YOR) {
        op = tok;
        REQUIRE(typ == ((op == T_YAND || op == T_YOR) ? LOGIC : NUM));
        REQUIRE(put_text(op == T_YDIV    ? " / "
                         : op == T_YMOD  ? " % "
                         : op == T_STAR  ? " * "
                         : op == T_PLUS  ? " + "
                         : op == T_MINUS ? " - "
                         : op == T_YAND  ? " & "
                                         : " | "));
        REQUIRE(next_token() && factor() &&
                typ == ((op == T_YAND || op == T_YOR) ? LOGIC : NUM));
    }
    return 1;
}
static int expression(void)
{
    int op, left;
    REQUIRE(++expr_depth <= 8 && put_text("(") && sum_expr() && put_text(")"));
    op = tok;
    left = typ;
    if (op == T_LT || op == T_GT || op == T_EQ) {
        REQUIRE(next_token());
        if (op == T_EQ)
            REQUIRE(put_text(" == "));
        else if (op == T_LT && tok == T_GT)
            REQUIRE(next_token() && put_text(" != "));
        else if (tok == T_EQ)
            REQUIRE(next_token() && put_text(op == T_LT ? " <= " : " >= "));
        else
            REQUIRE(put_text(op == T_LT ? " < " : " > "));
        REQUIRE(put_text("(") && sum_expr() && typ == left && put_text(")"));
        typ = LOGIC;
    }
    expr_depth--;
    return 1;
}
static int write_call(void)
{
    int line = tok == LINE, i;
    REQUIRE(next_token());
    if (tok == T_LP) {
        REQUIRE(next_token());
        for (;;) {
            if (tok == T_YSTRING && (!word[0] || word[1])) {
                /* Keep punctuation and escape-sensitive literals on the
                 * byte path. Plain text needs only one PCC call. */
                for (i = 0; word[i]; i++)
                    if (word[i] < 32 || word[i] > 126 || word[i] == '"' ||
                        word[i] == '\\' || word[i] == 'z' || word[i] == '(' || word[i] == ')')
                        break;
                if (!word[i] && i >= 4) {
                    REQUIRE(put_text("ptext(\"") && put_text(word) && put_text("\");\n"));
                } else {
                    for (i = 0; word[i]; i++)
                        REQUIRE(put_text("putchar(") && decimal(word[i]) && put_text(");\n"));
                }
                REQUIRE(next_token());
            } else
                REQUIRE(put_text("pwrite(") && expression() && put_text(",") && decimal(typ) &&
                        put_text(");\n"));
            if (tok != T_COMMA)
                break;
            REQUIRE(next_token());
        }
        REQUIRE(take(T_RP));
    } else
        REQUIRE(line);
    return !line || put_text("putchar(10);\n");
}
static int simple(void)
{
    Ref v;
    v = cur;
    REQUIRE(next_token());
    if (v.kind == PROC)
        return call_sub(&v) && put_text(";\n");
    if (v.kind == FUNC) {
        REQUIRE(v.slot == routine && put_text("result"));
        assigned = 1;
    } else
        REQUIRE(reference(&v, 1));
    REQUIRE(take(T_COLON) && take(T_EQ));
    if (v.kind != ARRAY && v.kind != REF)
        REQUIRE(put_text(" = "));
    REQUIRE(expression() && typ == (v.type & 3));
    if (v.kind == ARRAY || v.kind == REF)
        REQUIRE(put_text(")"));
    return put_text(";\n");
}
static int sequence(int stop)
{
    while (tok != stop) {
        REQUIRE(statement());
        if (tok != stop)
            REQUIRE(take(T_SEMI));
    }
    return next_token();
}
static int body(void) { return put_text("{\n") && statement() && put_text("}\n"); }
/* PCC keeps local names for the entire function. Give each computed
 * limit its own name, even for consecutive loops at the same depth. */
static int bound(int id, int value)
{
    return value >= 0 ? decimal(value) : put_text("lim") && decimal(id);
}
static int for_loop(void)
{
    Ref v;
    int down, value, id = ++loop_id;
    REQUIRE(next_token() && tok == VALUE && cur.type == NUM);
    v = cur;
    REQUIRE(available(&v, 1) && next_token());
    REQUIRE(take(T_COLON) && take(T_EQ) && put_text("{\n"));
    REQUIRE(ident(&v) && put_text(" = ") && expression() && typ == NUM && put_text(";\n{\n"));
    down = tok == T_YDOWNTO;
    REQUIRE((down || tok == T_YTO) && next_token());
    value = literal();
    if (value >= 0 && peek_token() == T_YDO)
        REQUIRE(next_token());
    else {
        value = -1;
        REQUIRE(put_text("int ") && bound(id,value) && put_text(";\n") &&
                bound(id,value) && put_text("=") && expression() &&
                typ == NUM && put_text(";\n"));
    }
    REQUIRE(take(T_YDO));
    /* Guard empty ranges once. Stop before incrementing at either extreme. */
    REQUIRE(put_text("if(") && ident(&v) && put_text(down ? ">=" : "<=") &&
            bound(id,value) && put_text("){\nwhile(1){\n"));
    locks[level] = 1 + v.slot + 4096 * v.dep;
    REQUIRE(statement());
    locks[level] = 0;
    REQUIRE(put_text("if(") && ident(&v) && put_text("==") && bound(id,value) &&
            put_text(")break;\n"));
    return ident(&v) && put_text(down ? "--;\n" : "++;\n") && put_text("}\n}\n}\n}\n");
}
static int statement(void)
{
    REQUIRE(++level <= 10);
    switch (tok) {
    case T_YBEGIN:
        REQUIRE(next_token() && sequence(T_YEND));
        break;
    case T_YIF:
        REQUIRE(next_token() && put_text("if(") && expression() && typ == LOGIC &&
                take(T_YTHEN) && put_text(")") && body());
        if (tok == T_YELSE)
            REQUIRE(next_token() && put_text("else ") && body());
        break;
    case T_YWHILE:
        REQUIRE(next_token() && put_text("while(") && expression() && typ == LOGIC &&
                take(T_YDO) && put_text(")") && body());
        break;
    case T_YREPEAT:
        REQUIRE(next_token() && put_text("do {\n") && sequence(T_YUNTIL));
        REQUIRE(put_text("} while(!(") && expression() && typ == LOGIC && put_text("));\n"));
        break;
    case T_YFOR:
        REQUIRE(for_loop());
        break;
    case PRINT:
    case LINE:
        REQUIRE(write_call());
        break;
    case VALUE:
    case REF:
    case ARRAY:
    case PROC:
    case FUNC:
        REQUIRE(simple());
        break;
    case T_SEMI:
    case T_YELSE:
    case T_YEND:
    case T_YUNTIL:
        break;
    default:
        return 0;
    }
    level--;
    return 1;
}
/* Save and restore the display even for mutually recursive siblings. */
static int display(void) { return put_text("d[") && decimal(depth) && put_text("]"); }
static int block(void)
{
    int slots, n = 0, i;
    depth = in_byte(&input);
    slots = get16();
    REQUIRE(depth >= 0 && depth <= 7 && slots >= 0 && slots <= 4096);
    memset(ready, 0, sizeof(ready));
    if (!has_routines && (depth || slots > 12 || slots != globals))
        REQUIRE(put_text("int g[") && decimal(globals + 128) &&
                put_text("];\nint d[8],top;\n"));
    if (depth)
        has_routines = 1;
    direct = !has_routines && slots <= 12 && slots == globals;
    if (depth) {
        REQUIRE(slots <= 128 && next_token() && (tok == PROC || tok == FUNC));
        routine = cur.slot;
        result_type = cur.type;
        assigned = 0;
        n = cur.size;
        REQUIRE(put_text("int v") && decimal(routine) && put_text("("));
        for (i = 0; i < n; i++) {
            if (i)
                REQUIRE(put_text(","));
            REQUIRE(put_text("a") && decimal(i));
        }
        REQUIRE(put_text(")\n"));
        for (i = 0; i < n; i++)
            REQUIRE(put_text("int a") && decimal(i) && put_text(";\n"));
        REQUIRE(put_text("{\nint old,mark,result;\nold=") && display() && put_text(";\n"));
        REQUIRE(display() && put_text("=top+") && decimal(globals) &&
                put_text(";\ntop=pcheck(top+") && decimal(slots) &&
                put_text(",129);\nmark=pmark();\n"));
        for (i = 0; i < n; i++) {
            ready[0] |= 1 << i;
            REQUIRE(put_text("g[") && position(depth, i) && put_text("]=a") && decimal(i) &&
                    put_text(";\n"));
        }
    } else if (direct) {
        /* Reserve at most 32 words of inline array storage. */
        int budget = 32;
        while ((i = get16()) != 0) {
            int length = get16();
            REQUIRE(i > 0 && i <= slots && length > 0);
            if (length <= budget) {
                small[i-1] = length;
                budget -= length;
            } else
                small[i-1] = -length;
        }
        for (i = 0; i < slots; i++) {
            REQUIRE(put_text("int q") && decimal(i));
            if (small[i] > 0)
                REQUIRE(put_text("[") && decimal(small[i]) && put_text("]"));
            REQUIRE(put_text(";\n"));
        }
        REQUIRE(put_text("int pasbody()\n{\n"));
    } else
        REQUIRE(put_text("int pasbody()\n{\ntop=0;\n"));
    if (direct) {
        for (i = 0; i < slots; i++)
            if (small[i] < 0)
                REQUIRE(put_text("q") && decimal(i) && put_text("=pnew(") &&
                        decimal(-small[i]) && put_text(");\n"));
    }
    while (!direct && (i = get16()) != 0) {
        REQUIRE(i > 0 && i <= slots && put_text("g[") && position(depth, i - 1));
        REQUIRE(put_text("]=pnew(") && decimal(get16()) && put_text(");\n"));
    }
    REQUIRE(next_token() && take(T_YBEGIN) && sequence(T_YEND));
    if (depth) {
        REQUIRE(put_text("pdrop(mark);\ntop=") && display() && put_text("-") &&
                decimal(globals) && put_text(";\n") && display() && put_text("=old;\n"));
        if (result_type)
            return assigned && put_text("return result;\n}\n");
    }
    if (!depth && profiled)
        REQUIRE(put_text("z81(0);\n"));
    return put_text("return 0;\n}\n");
}
static int translate(void)
{
    int n = get16();
    globals = n;
    REQUIRE(n >= 0 && n <= 4096);
    REQUIRE(next_token());
    do {
        REQUIRE(tok == BODY && block());
    } while (depth);
    /* A negative VAR handle encodes -1-offset in the paged array.
     * Each access goes through the runtime, even after page eviction. */
    if (need_refs)
        REQUIRE(put_text("int pget(i)\nint i;\n{\nif(i<0)return pload(-1-i);\nreturn g[i];\n}\n"
                         "int pset(i,n)\nint i,n;\n{\nif(i<0)return "
                         "pstore(-1-i,n);\ng[i]=n;\nreturn n;\n}\n"));
    return tok == T_EOF && in_byte(&input) == -1;
}
#define PASS_MESSAGE "GEN OK"
#define INLINE_POST
#include "entry.h"
