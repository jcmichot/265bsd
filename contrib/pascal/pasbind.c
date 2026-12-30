/* Bind lexical scopes and types, then serialize each body with its resolved
 * references. Nested bodies precede their enclosing routine in the stream. */
#include "passio.h"
#include "tokens.h"
#define SYMBOL_PASS
#include "symbols.h"
#include "ir.h"
static PassInput input;
static PassOutput dest;
#define BIND_PASS
#include "diagnose.h"
#define DIAGNOSE() diagnostic("declaration or unknown name")
static char word[64];
/* Named arrays carry an identity tag in the high six type bits.
 * Signatures record that tag even when the routine scope has been popped. */
static unsigned char arraytags[96], tagpos, tagid;
static int tok, count, scope, depth, slots;
static int next_token(void)
{
    int i = 0, c;
    tok = lexbyte();
    REQUIRE(tok >= 0 && tok <= T_YDOTDOT);
    if (tok >= T_YID && tok <= T_YSTRING) {
        do {
            c = in_byte(&input);
            REQUIRE(c >= 0 && i < 64);
            word[i++] = c;
        } while (c);
        REQUIRE(tok == T_YSTRING || (i > 1 && i <= 16));
    }
    return 1;
}
static int take(int t) { return tok == t && next_token(); }
static int lookup(void)
{
    int n = heads[bucket(word)];
    while (n) {
        Symbol *item = sym(n - 1);
        if (!strcmp(item->name, word))
            return n - 1;
        n = item->link;
    }
    return -1;
}
static int declare_name(int type)
{
    Symbol *item;
    unsigned h;
    REQUIRE(tok == T_YID && count < 32767 && lookup() < scope);
    REQUIRE(strcmp(word, "true") && strcmp(word, "false") && strcmp(word, "integer"));
    REQUIRE(strcmp(word, "char") && strcmp(word, "boolean"));
    REQUIRE(strcmp(word, "write") && strcmp(word, "writeln"));
    h = bucket(word);
    item = sym(count);
    memset(item, 0, sizeof(Symbol));
    strcpy(item->name, word);
    item->kind = type;
    item->link = heads[h];
    heads[h] = ++count;
    return next_token();
}
static int byte(int n) { return out_byte(&dest, n); }
static int put16(unsigned n) { return byte(n & 255) && byte(n >> 8); }
static int named(const char *s) { return tok == T_YID && !strcmp(word, s); }
static int literal(int *type)
{
    int i = 0, n = 0, neg = tok == T_MINUS;
    *type = 0;
    if (neg || tok == T_PLUS)
        REQUIRE(next_token());
    if (tok == T_YINT) {
        *type = NUM;
        while (word[i])
            n = n * 10 + (word[i++] - '0');
    } else if (tok == T_YSTRING && word[0] && !word[1]) {
        n = word[0];
        *type = CHARACT;
    } else if (named("true") || named("false")) {
        n = named("true");
        *type = LOGIC;
    } else {
        i = lookup();
        REQUIRE(tok == T_YID && i >= 0 && sym(i)->kind == CONSTANT && sym(i)->type);
        n = (short)sym(i)->slot;
        *type = sym(i)->type;
    }
    REQUIRE(next_token());
    return neg ? -n : n;
}
static int bound(void)
{
    int t, n = literal(&t);
    return t == NUM && n >= 0 ? n : -1;
}
static Symbol spec;
static int scalar(void)
{
    int i;
    if (named("integer"))
        return NUM;
    if (named("boolean"))
        return LOGIC;
    if (named("char"))
        return CHARACT;
    i = lookup();
    if (tok != T_YID || i < 0 || sym(i)->kind != ALIAS || sym(i)->arity)
        return 0;
    return sym(i)->type;
}
static int read_type(void)
{
    int i, hi;
    memset(&spec, 0, sizeof(spec));
    if (tok == T_YARRAY) {
        REQUIRE(next_token() && take(T_LB));
        i = bound();
        REQUIRE(i >= 0 && take(T_YDOTDOT));
        hi = bound();
        REQUIRE(hi >= i && hi - i < 32767);
        spec.lower = i;
        spec.arity = hi - i + 1;
        if (tok == T_COMMA) {
            REQUIRE(next_token());
            i = bound();
            REQUIRE(i >= 0 && take(T_YDOTDOT));
            hi = bound();
            REQUIRE(hi >= i && hi - i < 32767 / spec.arity);
            spec.second = i;
            spec.width = hi - i + 1;
        }
        REQUIRE(take(T_RB) && take(T_YOF));
    } else if (tok == T_YID) {
        i = lookup();
        if (i >= 0 && sym(i)->kind == ALIAS && sym(i)->type) {
            spec = *sym(i);
            return next_token();
        }
    }
    spec.type = scalar();
    return spec.type && next_token();
}
static int declarations(void)
{
    int first, i, t, n, section;
    Symbol *s;
    while (tok == T_YCONST || tok == T_YTYPE || tok == T_YVAR) {
        section = tok;
        REQUIRE(next_token());
        while (tok == T_YID) {
            first = count;
            if (section == T_YCONST) {
                REQUIRE(declare_name(CONSTANT) && take(T_EQ));
                n = literal(&t);
                REQUIRE(t);
                sym(first)->type = t;
                sym(first)->slot = n;
            } else {
                if (section == T_YTYPE)
                    REQUIRE(declare_name(ALIAS) && take(T_EQ));
                else {
                    REQUIRE(declare_name(VALUE));
                    while (tok == T_COMMA)
                        REQUIRE(next_token() && declare_name(VALUE));
                    REQUIRE(take(T_COLON));
                }
                REQUIRE(read_type());
                if (section == T_YTYPE && spec.arity && spec.type < 4) {
                    REQUIRE(tagid < 63);
                    spec.type |= (++tagid) << 2;
                }
                for (i = first; i < count; i++) {
                    s = sym(i);
                    s->type = spec.type;
                    s->lower = spec.lower;
                    s->second = spec.second;
                    s->width = spec.width;
                    s->arity = spec.arity;
                    if (section == T_YVAR) {
                        if (spec.arity)
                            s->kind = ARRAY;
                        s->depth = depth;
                        s->slot = slots++;
                    }
                }
            }
            REQUIRE(take(T_SEMI));
        }
    }
    return 1;
}
/* Parameter types occupy two bits each. A separate mask marks VAR. */
static int parameters(int r)
{
    int first, i, t, k, types = 0, refs = 0, arrays = 0, a;
    sym(r)->depth = tagpos;
    if (tok == T_LP) {
        REQUIRE(next_token());
        for (;;) {
            first = count;
            k = tok == T_YVAR ? REF : VALUE;
            if (k == REF)
                REQUIRE(next_token());
            REQUIRE(declare_name(k));
            while (tok == T_COMMA)
                REQUIRE(next_token() && declare_name(k));
            REQUIRE(take(T_COLON));
            a = lookup();
            if (k == REF && a >= 0 && sym(a)->kind == ALIAS && sym(a)->arity) {
                spec = *sym(a);
                t = spec.type;
                k = ARRAY;
            } else
                t = scalar();
            REQUIRE(t && next_token());
            for (i = first; i < count; i++) {
                REQUIRE(slots < 8);
                sym(i)->slot = slots;
                sym(i)->depth = depth;
                sym(i)->type = t;
                if (k == ARRAY) {
                    sym(i)->kind = ARRAY;
                    sym(i)->arity = spec.arity;
                    sym(i)->lower = spec.lower;
                    sym(i)->width = spec.width;
                    sym(i)->second = spec.second;
                    arrays |= 1 << slots;
                    REQUIRE(tagpos < 96);
                    arraytags[tagpos++] = t;
                }
                types |= (unsigned)(t & 3) << (slots * 2);
                if (k == REF)
                    refs |= 1 << slots;
                slots++;
            }
            if (tok != T_SEMI)
                break;
            REQUIRE(next_token());
        }
        REQUIRE(take(T_RP));
    }
    sym(r)->width = arrays;
    sym(r)->arity = slots;
    sym(r)->lower = types;
    sym(r)->second = refs;
    if (sym(r)->kind == FUNC) {
        REQUIRE(take(T_COLON));
        t = scalar();
        REQUIRE(t && next_token());
        sym(r)->type = t;
    }
    return 1;
}
static int emit_id(int i)
{
    Symbol *s;
    if (i < 0) {
        /* Intrinsic signatures are internal, with at most two operands. */
        if (word[0] == 'z' && word[1] == 'z' && word[3] >= '0' && word[3] <= '9') {
            int code = atoi(word + 3);
            int kind = word[2] == 'p' ? PROC : FUNC;
            int type = word[2] == 'b' ? LOGIC : word[2] == 'c' ? CHARACT : NUM;
            REQUIRE(code >= 0 && code <= 99);
            return byte(kind) && byte(type) && put16(30000 + code) && byte(0) && put16(2) &&
                   put16(0) && put16(0) && put16(0);
        }
        if (named("write"))
            return byte(PRINT);
        if (named("writeln"))
            return byte(LINE);
        if (named("true") || named("false"))
            return byte(CONSTANT) && byte(LOGIC) && put16(named("true"));
        i = lookup();
    }
    REQUIRE(i >= 0);
    s = sym(i);
    REQUIRE(s->kind != ALIAS && byte(s->kind) && byte(s->type) && put16(s->slot));
    if (s->kind == CONSTANT)
        return 1;
    REQUIRE(byte(s->depth));
    if (s->kind == VALUE || s->kind == REF)
        return 1;
    REQUIRE(put16(s->arity) && put16(s->lower) && put16(s->second) && put16(s->width));
    if (s->kind != ARRAY && s->width) {
        int n = s->depth, j;
        for (j = 0; j < s->arity; j++)
            if (s->width & (1 << j))
                REQUIRE(byte(arraytags[n++]));
    }
    return 1;
}
static int body(int r)
{
    int i, n = 0;
    Symbol *s;
    int params = depth ? sym(r)->arity : 0;
    REQUIRE(byte(BODY) && byte(depth) && put16(slots));
    if (depth)
        REQUIRE(emit_id(r));
    for (i = scope; i < count; i++) {
        s = sym(i);
        REQUIRE(s->pending != 1);
        if (s->kind == ARRAY && s->pending != 2 && i >= scope + params)
            REQUIRE(put16(s->slot + 1) && put16(!strcmp(s->name,"zzheap")?0:s->arity * (s->width ? s->width : 1)));
    }
    REQUIRE(put16(0) && tok == T_YBEGIN);
    do {
        if (tok == T_YBEGIN)
            n++;
        if (tok == T_YEND)
            n--;
        REQUIRE(location());
        if (tok == T_YID)
            REQUIRE(emit_id(-1));
        else {
            REQUIRE(tok && byte(tok));
            if (tok <= T_YSTRING)
                REQUIRE(out_bytes(&dest, word, strlen(word) + 1));
        }
        REQUIRE(next_token());
    } while (n);
    return 1;
}
static int routineno;
/* Forward parameters are kept outside the hash chains until the
 * abbreviated definition reopens their scope. */
static int block(int r)
{
    int save, base, i, k, j, old;
    Symbol *s;
    REQUIRE(declarations());
    if (!depth)
        REQUIRE(put16(slots));
    while (tok == T_YFUNCTION || tok == T_YPROCEDURE) {
        k = tok == T_YFUNCTION ? FUNC : PROC;
        REQUIRE(depth < 7 && next_token() && tok == T_YID);
        i = lookup();
        old = i >= scope;
        if (old) {
            REQUIRE(sym(i)->pending && sym(i)->kind == k && next_token());
            sym(i)->pending = 0;
        } else {
            i = count;
            REQUIRE(declare_name(k));
            sym(i)->slot = ++routineno;
        }
        save = scope;
        base = slots;
        scope = count;
        slots = 0;
        depth++;
        if (old) {
            slots = sym(i)->arity;
            for (j = 0; j < slots; j++) {
                spec = *sym(i + 1 + j);
                s = sym(count);
                *s = spec;
                s->pending = 0;
                s->link = heads[bucket(spec.name)];
                heads[bucket(spec.name)] = ++count;
            }
        } else
            REQUIRE(parameters(i));
        REQUIRE(take(T_SEMI));
        if (tok == T_YFORWARD) {
            REQUIRE(!old && next_token() && take(T_SEMI));
            sym(i)->pending = 1;
        } else
            REQUIRE(block(i) && take(T_SEMI));
        j = count;
        while (count > scope) {
            s = sym(--count);
            if (s->pending != 2)
                heads[bucket(s->name)] = s->link;
        }
        if (sym(i)->pending) {
            /* Hidden copies must not be popped a second time. */
            while (count < j)
                sym(count++)->pending = 2;
        }
        depth--;
        scope = save;
        slots = base;
    }
    return body(r);
}
static int translate(void)
{
    REQUIRE(next_token() && take(T_YPROG) && take(T_YID) && take(T_LP));
    if (named("input"))
        REQUIRE(next_token() && take(T_COMMA));
    REQUIRE(named("output") && next_token() && take(T_RP) && take(T_SEMI));
    return block(-1) && take(T_DOT) && !tok && byte(0);
}
static int run_generator(void)
{
    int ok;
    if (setjmp(recovery)) {
        end_symbols();
        return 0;
    }
    begin_symbols();
    ok = translate();
    end_symbols();
    return ok;
}
#define PASS_MESSAGE "BIND OK"
#include "entry.h"
