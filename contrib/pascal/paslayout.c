/* Extended fixed layouts. Every subscript is checked against its own
 * domain before conversion to a paged, row-major word offset. */
#define PASS_MESSAGE "LAYOUT OK"
#define CAPTURE_OFFSET
#include "scan.h"
#ifdef PASCAL_X80
#include "fastalloc.h"
#endif
typedef struct Shape Shape;
typedef struct Binding Binding;
struct Binding {
    char id[16];
    int offset;
    Shape *type;
    Binding *next;
};
struct Shape {
    int size, lo, count;
    Shape *elem;
    Binding *fields;
};
static Binding *types, *variables, *constants;
static Shape scalar = {1, 0, 0, 0, 0};
static int depth, rank;
static void *allocnode(unsigned n)
{
    void *p;
#ifdef PASCAL_X80
    p = fastalloc(n);
#else
    p = malloc(n);
#endif
    if (!p)
        error("layout memory");
    return memset(p, 0, n);
}
static Binding *findid(Binding *p)
{
    for (; p; p = p->next)
        if (eq(p->id))
            return p;
    return 0;
}
static Binding *bindid(Binding **list)
{
    Binding *p;
    if (!alpha(*token) || findid(*list))
        error("duplicate declaration");
    p = allocnode(sizeof(Binding));
    strcpy(p->id, token);
    p->next = *list;
    *list = p;
    next();
    return p;
}
static int boundval(void)
{
    int n, neg = eq("-");
    Binding *p;
    if (neg)
        next();
    p = findid(constants);
    if (p)
        n = p->offset;
    else if (digit(*token) && strlen(token) <= 5 && atol(token) <= 32767)
        n = atoi(token);
    else
        error("ordinal bound");
    next();
    return neg ? -n : n;
}
static Shape *readshape(void);
static Shape *dimension(void)
{
    Shape *s;
    int hi;
    Binding *r;
    if (++rank > 12)
        error("too many dimensions");
    s = allocnode(sizeof(Shape));
    r = findid(types);
    if (r && r->type->count && !r->type->elem) {
        s->lo = r->type->lo;
        s->count = r->type->count;
        next();
    } else {
        s->lo = boundval();
        need("..");
        hi = boundval();
        if (hi < s->lo || (long)hi - s->lo >= 32767)
            error("index domain");
        s->count = hi - s->lo + 1;
    }
    if (eq(",")) {
        next();
        s->elem = dimension();
    } else {
        need("]");
        need("of");
        s->elem = readshape();
    }
    if (s->elem->size <= 0 || s->count > 32767 / s->elem->size)
        error("array too large");
    s->size = s->count * s->elem->size;
    rank--;
    return s;
}
static Shape *readshape(void)
{
    Binding *p, *mark;
    Shape *s, *child;
    if (++depth > 10)
        error("layout nesting");
    if (eq("record")) {
        next();
        s = allocnode(sizeof(Shape));
        while (!eq("end")) {
            mark = s->fields;
            for (;;) {
                bindid(&s->fields);
                if (!eq(","))
                    break;
                next();
            }
            need(":");
            child = readshape();
            for (p = s->fields; p != mark; p = p->next) {
                if (child->size > 32767 - s->size)
                    error("record too large");
                p->type = child;
                p->offset = s->size;
                s->size += child->size;
            }
            if (eq(";"))
                next();
            else if (!eq("end"))
                error("field separator");
        }
        next();
    } else if (eq("array")) {
        next();
        need("[");
        s = dimension();
    } else if (eq("integer")) {
        s = &scalar;
        next();
    } else {
        p = findid(types);
        if (!p || !p->type)
            error("unknown layout type");
        s = p->type;
        next();
    }
    depth--;
    return s;
}
static int keyword(void) { return eq("var") || eq("type") || eq("const") || eq("begin"); }
static void declarations(void)
{
    Binding *p, *q, *mark;
    Shape *s;
    int n, lo, hi;
    while (!eq("begin")) {
        if (eq("const")) {
            copy();
            while (!keyword()) {
                emit(token);
                p = bindid(&constants);
                need("=");
                emit("=");
                p->offset = boundval();
                if (p->offset < 0)
                    emit("-");
                num(abs(p->offset));
                need(";");
                emit(";");
            }
        } else if (eq("type")) {
            next();
            while (!keyword()) {
                p = bindid(&types);
                need("=");
                if (eq("(") || digit(*token) || eq("-")) {
                    s = allocnode(sizeof(Shape));
                    s->size = 1;
                    if (eq("(")) {
                        next();
                        emit("const");
                        n = 0;
                        for (;;) {
                            emit(token);
                            q = bindid(&constants);
                            q->offset = n;
                            emit("=");
                            num(n++);
                            emit(";");
                            if (!eq(","))
                                break;
                            next();
                        }
                        need(")");
                        s->count = n;
                    } else {
                        lo = boundval();
                        need("..");
                        hi = boundval();
                        if (hi < lo || (long)hi - lo >= 32767)
                            error("bad interval");
                        s->lo = lo;
                        s->count = hi - lo + 1;
                    }
                    p->type = s;
                } else
                    p->type = readshape();
                need(";");
            }
        } else if (eq("var")) {
            next();
            while (!keyword()) {
                mark = variables;
                emit("var");
                for (;;) {
                    emit(token);
                    bindid(&variables);
                    if (!eq(","))
                        break;
                    copy();
                }
                need(":");
                s = readshape();
                need(";");
                for (p = variables; p != mark; p = p->next)
                    p->type = s;
                emit(":");
                if (s->elem || s->fields) {
                    emit("array [ 0 ..");
                    num(s->size - 1);
                    emit("] of");
                }
                emit("integer ;");
            }
        } else
            error("layout declaration");
    }
}
static void subscript(Shape *s)
{
    int d = 0;
    emit("+ zzf38 ( (");
    while (*token) {
        if (!d && (eq("]") || eq(",")))
            break;
        if (eq("(") || eq("["))
            d++;
        if (eq(")") || eq("]"))
            d--;
        copy();
    }
    emit(")");
    emit(s->lo < 0 ? "+" : "-");
    num(abs(s->lo));
    emit(",");
    num(s->count);
    emit(") *");
    num(s->elem->size);
}
static Shape *designator(Binding *v)
{
    Binding *p;
    Shape *s = v->type;
    next();
    offsetUsed = 0;
    collecting = 1;
    emit("0");
    while (s->elem || s->fields) {
        if (!eq(".") && !eq("["))
            break;
        if (s->fields) {
            need(".");
            p = findid(s->fields);
            if (!p)
                error("unknown field");
            emit("+");
            num(p->offset);
            s = p->type;
            next();
        } else {
            need("[");
            for (;;) {
                if (!s->elem)
                    error("rank mismatch");
                subscript(s);
                s = s->elem;
                if (!eq(","))
                    break;
                next();
            }
            need("]");
        }
    }
    collecting = 0;
    return s;
}
static void accessitem(Binding *v)
{
    Binding *source;
    Shape *target = designator(v);
    if (!target->elem && !target->fields) {
        emit(v->id);
        emit("[");
        emit(offsetText);
        emit("]");
        return;
    }
    /* Evaluate each index once, including for self-assignment. */
    need(":=");
    emit("begin zzleft :=");
    emit(offsetText);
    emit("; zzright :=");
    source = findid(variables);
    if (!source || designator(source) != target)
        error("incompatible copy");
    emit(offsetText);
    emit("; for zzcopy:=0 to");
    num(target->size - 1);
    emit("do");
    emit(v->id);
    emit("[zzleft + zzcopy] :=");
    emit(source->id);
    emit("[zzright + zzcopy] end");
}
static void process(void)
{
    int active = 0, skip = 0, brackets = 0, commas = 0, records = 0;
    Binding *p;
#ifdef PASCAL_X80
    fastinit();
#endif
    /* Leave the scalar, routine and tagged-variant paths to pasdata. */
    while (*token) {
        if (eq("record"))
            records++;
        if (eq("[")) {
            brackets++;
            commas = 0;
        }
        if (eq("]"))
            brackets--;
        if (brackets && (eq("-") || (eq(",") && ++commas >= 2)))
            active = 1;
        if (eq("procedure") || eq("function") || eq("case") || eq("^") || eq("with") ||
            eq("boolean") || eq("char") || eq("label"))
            skip = 1;
        next();
    }
    input.offset = input.cursor = input.count = 0;
    ch = 0;
    line = 1;
    advance();
    next();
    if (skip || (!active && !records)) {
        while (*token)
            copy();
        return;
    }
    while (!eq(";"))
        copy();
    copy();
    emit("var zzcopy,zzleft,zzright : integer ;");
    declarations();
    while (*token) {
        p = findid(variables);
        if (p && (p->type->fields || p->type->elem))
            accessitem(p);
        else
            copy();
    }
}
