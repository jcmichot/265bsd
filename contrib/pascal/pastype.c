/* Extended fixed layouts. Every subscript is checked against its own
 * domain before conversion to a paged, row-major word offset. */
#define PASS_MESSAGE "NUM TYPES OK"
#define CAPTURE_OFFSET
#include "scan.h"
#ifdef PASCAL_X80
#include "fastalloc.h"
#endif
typedef struct Shape Shape;
typedef struct Binding Binding;
struct Binding {
    char id[16];
    int offset, param, file, local;
    Shape *type;
    Binding *next;
};
struct Shape {
    int size, lo, count, tag;
    Shape *elem;
    Binding *fields;
};
static Binding *types, *variables, *constants;
static Shape scalar = {2, 0, 0, 1, 0, 0}, singleType = {2, 0, 0, 2, 0, 0},
             realType = {4, 0, 0, 3, 0, 0};
static int typeSerial = 5, channels, framesize, localScope;
static Binding *routines, *outerVars, *functionResult;
static int depth, rank;
#ifdef EXTRA
static int routineSerial;
static Shape bitset = {16, 0, 0, 4, 0, 0};
static Binding *targets, *contextRecord, *implicitField;
static int contextDepth;
static Shape *target(Shape *s)
{
    Binding *p;
    for (p = targets; p; p = p->next)
        if (p->type == s) {
            /* Built-in scalar types have no user-defined type binding. */
            Binding *t;
            if (!strcmp(p->id, "integer") || !strcmp(p->id, "longint") ||
                !strcmp(p->id, "integer32"))
                return &scalar;
            if (!strcmp(p->id, "single"))
                return &singleType;
            if (!strcmp(p->id, "real") || !strcmp(p->id, "double"))
                return &realType;
            for (t = types; t; t = t->next)
                if (!strcmp(p->id, t->id) && t->type)
                    return t->type;
        }
    error("unresolved pointer");
    return 0;
}
#endif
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
    for (p = *list; p; p = p->next) {
        if (list == &variables && localScope && p == outerVars)
            break;
        if (eq(p->id))
            error("duplicate declaration");
    }
    if (!alpha(*token))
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
    s->tag = ++typeSerial;
    r = findid(types);
    if (r && r->type && r->type->count && !r->type->elem) {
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
#ifdef EXTRA
    int origin = 0, maximum = 0;
    if (eq("zzbits")) {
        next();
        return &bitset;
    }
    if (eq("^")) {
        next();
        p = allocnode(sizeof(Binding));
        strcpy(p->id, token);
        next();
        p->next = targets;
        targets = p;
        p->type = s = allocnode(sizeof(Shape));
        s->tag = 5;
        s->size = 2;
        return s;
    }
#endif
    if (++depth > 10)
        error("layout nesting");
    if (eq("record")) {
        next();
        s = allocnode(sizeof(Shape));
        s->tag = ++typeSerial;
        while (!eq("end")) {
#ifdef EXTRA
            if (eq(";")) {
                next();
                continue;
            }
            if (eq("zzunion")) {
                origin = s->size;
                next();
                continue;
            }
            if (eq("zzarm")) {
                if (s->size > maximum)
                    maximum = s->size;
                s->size = origin;
                next();
                continue;
            }
#endif
            mark = s->fields;
            for (;;) {
                bindid(&s->fields);
                if (!eq(","))
                    break;
                next();
            }
            need(":");
            child = readshape();
            /* Binding lists are prepended. Reverse this group to preserve
             * source order in binary record components. */
            {
                Binding *head = mark, *following;
                for (p = s->fields; p != mark; p = following) {
                    following = p->next;
                    p->next = head;
                    head = p;
                }
                s->fields = head;
            }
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
#ifdef EXTRA
        if (maximum > s->size)
            s->size = maximum;
#endif
        next();
    } else if (eq("array")) {
        next();
        need("[");
        s = dimension();
    } else if (eq("single")) {
        s = &singleType;
        next();
    } else if (eq("double") || eq("real")) {
        s = &realType;
        next();
    } else if (eq("integer") || eq("longint") || eq("integer32")) {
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
static void describe(Shape *s)
{
    num(s->tag);
    num(s->size);
}
static void reserve(Binding *p, Shape *s)
{
    p->type = s;
    p->local = localScope;
    if (s->size < 1 || s->size > 32767 - framesize)
        error("numeric frame too large");
    p->offset = framesize;
    framesize += s->size;
}
/* Named ordinal domains can be used as dimensions without expanding an
 * array. Their constants occupy no words in the generated executable. */
static Shape *namedtype(void)
{
    Binding *p;
    Shape *s;
    int high;
    if (!eq("(") && !eq("-") && !digit(*token) && !findid(constants))
        return readshape();
    s = allocnode(sizeof(Shape));
    s->size = 2;
    s->tag = 1;
    if (eq("(")) {
        next();
        for (;;) {
            p = bindid(&constants);
            p->offset = s->count++;
            if (!eq(","))
                break;
            next();
        }
        need(")");
    } else {
        s->lo = boundval();
        need("..");
        high = boundval();
        if (high < s->lo || (long)high - s->lo >= 32767)
            error("index domain");
        s->count = high - s->lo + 1;
    }
    return s;
}
static void declarations(void)
{
    Binding *p, *mark;
    Shape *s;
    int file;
    if (eq("const")) {
        next();
        while (!eq("type") && !eq("var") && !eq("begin") && !eq("procedure") &&
               !eq("function")) {
            p = bindid(&constants);
            need("=");
            p->offset = boundval();
            need(";");
        }
    }
    if (eq("type")) {
        next();
        while (!eq("var") && !eq("begin") && !eq("procedure") && !eq("function")) {
            p = bindid(&types);
            need("=");
            p->type = namedtype();
            need(";");
        }
    }
    if (!eq("var"))
        return;
    next();
    while (!eq("begin") && !eq("procedure") && !eq("function")) {
        mark = variables;
        for (;;) {
            bindid(&variables);
            if (!eq(","))
                break;
            next();
        }
        need(":");
        file = eq("file");
        if (file) {
            next();
            need("of");
        }
        s = readshape();
        need(";");
        for (p = variables; p != mark; p = p->next) {
            reserve(p, s);
            if (file) {
                if (localScope || ++channels > 4)
                    error("numeric file limit");
                p->file = channels;
            }
        }
    }
}
static void item(void);
/* Reserve a small prefix before emitting the address. Field selection
 * determines the final type, which is filled in after the last selector. */
static void place(Binding *v)
{
    Shape *s = v->type;
    Binding *p;
    int at = offsetUsed;
    char prefix[20];
    if (++depth > 9)
        error("index nesting");
    collecting = 1;
    emit("v                (");
#ifdef EXTRA
    if (v->local && v->local != localScope) {
        emit("display [");
        num(9 * v->local + v->param);
        emit("]");
        if (!v->param) {
            emit("+");
            num(v->offset);
        }
    } else
#endif
        if (v->param) {
        emit("arg");
        num(v->param);
    } else {
        if (v->local)
            emit("base +");
        num(v->offset);
    }
#ifdef EXTRA
    if (implicitField) {
        emit("+");
        num(implicitField->offset);
        s = implicitField->type;
        implicitField = 0;
    }
#endif
    if (v->file)
        need("^");
    while (eq("[") || eq(".") || eq("^")) {
#ifdef EXTRA
        if (eq("^")) {
            if (s->tag != 5)
                error("pointer expected");
            if (offsetUsed + 5 >= sizeof(offsetText))
                error("pointer depth");
            memmove(offsetText + at + 23, offsetText + at + 19, offsetUsed - at - 19);
            memcpy(offsetText + at + 19, "pd (", 4);
            offsetUsed += 4;
            emit(")");
            s = target(s);
            next();
            continue;
        }
#endif
        if (eq(".")) {
            next();
            p = findid(s->fields);
            if (!p)
                error("unknown field");
            emit("+");
            num(p->offset);
            s = p->type;
            next();
        } else {
            next();
            for (;;) {
                if (!s->elem)
                    error("invalid index");
                /* Fold only one unsigned decimal token. Keep the checked
                 * path for dynamic, compound or out-of-range subscripts. */
                {
                    unsigned mark = offsetUsed, length = strlen(token);
                    int value = -1;
                    if (digit(*token) && (length < 5 ||
                            (length == 5 && strcmp(token, "32767") <= 0)))
                        value = atoi(token);
                    emit("+ index (");
                    while (!eq(",") && !eq("]"))
                        item();
                    if (value >= 0 && value >= s->lo &&
                        (unsigned)value - (unsigned)s->lo < (unsigned)s->count &&
                        offsetUsed == mark + sizeof("+ index (") + length + 1) {
                        offsetUsed = mark;
                        emit("+");
                        num((value - s->lo) * s->elem->size);
                    } else {
                        emit(",");
                        if (s->lo < 0)
                            emit("-");
                        num(abs(s->lo));
                        emit(",");
                        num(s->count);
                        emit(") *");
                        num(s->elem->size);
                    }
                }
                s = s->elem;
                if (!eq(","))
                    break;
                next();
            }
            need("]");
        }
    }
    emit(")");
    strcpy(prefix, "v ");
    itoa(s->tag, prefix + 2, 10);
    strcat(prefix, " ");
#ifdef EXTRA
    if (s->tag == 5)
        s = target(s);
#endif
    itoa(s->size, prefix + strlen(prefix), 10);
    memcpy(offsetText + at, prefix, strlen(prefix));
    if (!--depth) {
        collecting = 0;
        emit(offsetText);
        offsetUsed = 0;
    }
}
static void item(void)
{
    Binding *p = findid(variables);
#ifdef EXTRA
    if (contextRecord && (implicitField = findid(contextRecord->type->fields)) != 0) {
        next();
        place(contextRecord);
        return;
    }
#endif
    if (p) {
        next();
        if (p == functionResult && eq("(")) {
            emit("call");
            num(localScope);
        } else if (p->file && !eq("^")) {
            emit("channel");
            num(p->file);
            num(p->offset);
            describe(p->type);
        } else
            place(p);
    } else if ((p = findid(constants)) != 0) {
        if (p->offset < 0)
            emit("-");
        num(abs(p->offset));
        next();
    } else if ((p = findid(routines)) != 0) {
        emit("call");
        num(p->offset);
        next();
    } else
        copy();
}
static void body(void)
{
    int n = 0;
    emit("frame");
    num(framesize);
    if (!eq("begin"))
        error("body expected");
    do {
#ifdef EXTRA
        if (eq("with")) {
            next();
            if (contextRecord || !(contextRecord = findid(variables)) ||
                !contextRecord->type->fields)
                error("WITH record");
            next();
            need("do");
            if (!eq("begin"))
                error("WITH block");
            contextDepth = n + 1;
        }
        if (eq("end") && n == contextDepth)
            contextRecord = 0;
#endif
        if (eq("begin"))
            n++;
        if (eq("end"))
            n--;
        item();
    } while (n);
}
static void routine(int number)
{
    Binding *saved = variables, *r, *p, *params[8];
    Shape *s;
    int ref, n = 0, i, fn = eq("function");
    Binding *savedTypes = types, *savedConstants = constants;
#ifdef EXTRA
    int parent = localScope, oldframe = framesize;
    Binding *parentResult = functionResult, *oldOuter = outerVars;
#endif
    outerVars = saved;
    functionResult = 0;
    next();
    r = bindid(&routines);
    r->offset = number;
    emit("routine");
    num(number);
    localScope = number;
    framesize = 0;
    if (eq("(")) {
        next();
        while (!eq(")")) {
            ref = eq("var");
            if (ref)
                next();
            i = n;
            for (;;) {
                if (n == 8)
                    error("parameter limit");
                params[n++] = bindid(&variables);
                if (!eq(","))
                    break;
                next();
            }
            need(":");
            s = readshape();
            for (; i < n; i++) {
                p = params[i];
                if (ref) {
                    p->local = localScope;
                    p->type = s;
                    p->param = i + 1;
                } else
                    reserve(p, s);
                emit(ref ? "ref" : "val");
                describe(s);
                num(p->offset);
            }
            if (eq(";"))
                next();
            else if (!eq(")"))
                error("parameter separator");
        }
        next();
    }
    emit("result");
    if (fn) {
        need(":");
        s = readshape();
        if (s->tag > 3)
            error("scalar result required");
        p = allocnode(sizeof(Binding));
        strcpy(p->id, r->id);
        p->next = variables;
        variables = p;
        functionResult = p;
        reserve(p, s);
        describe(s);
        num(p->offset);
    } else
        num(0);
    need(";");
    declarations();
#ifdef EXTRA
    while (eq("procedure") || eq("function")) {
        if (++routineSerial > 12)
            error("routine limit");
        routine(routineSerial);
    }
#endif
    body();
    routines = r;
    need(";");
    localScope = 0;
    variables = saved;
    types = savedTypes;
    constants = savedConstants;
    functionResult = 0;
#ifdef EXTRA
    localScope = parent;
    framesize = oldframe;
    outerVars = oldOuter;
    functionResult = parentResult;
#endif
}
static void process(void)
{
    int g, n = 0;
#ifdef PASCAL_X80
    fastinit();
#endif
    need("program");
    while (!eq(";")) {
        if (!*token)
            error("program heading");
        next();
    }
    next();
    declarations();
    g = framesize;
    while (eq("procedure") || eq("function")) {
        if (++n > 12)
            error("routine limit");
#ifdef EXTRA
        if (++routineSerial > 12)
            error("routine limit");
        routine(routineSerial);
#else
        routine(n);
#endif
    }
    framesize = g;
    emit("main");
    body();
    need(".");
}
