/* Translate the type-annotated stream into K&R C. All arguments in
 * Pascal-to-Pascal calls are offsets, independent of their source width. */
#define PASS_MESSAGE "NUM CODE OK"
#define CAPTURE_OFFSET
#include "scan.h"
enum { INT32 = 1, F32, F64 };
typedef struct {
    unsigned char tag, ref;
    int size, off;
} Parameter;
typedef struct {
    int count, result, offset;
    Parameter args[8];
} Signature;
static Signature signatures[13];
static int depth, stdepth, width, functions, loop_id, subscripts;
static const char *ct[] = {"int", "long", "float", "double"};
static const char *loads[] = {"", "gl(", "gs(", "gd("};
static const char *stores[] = {"", "nl =", "ns =", "nd ="};
static const char *writes[] = {"", "put2(&nl,", "put2(&ns,", "put4(&nd,"};
static const char *arguments[] = {"", "al(", "asf(", "ad("};
static int readnum(void)
{
    int n;
    if (!digit(*token))
        error("number expected");
    n = atoi(token);
    next();
    return n;
}
static void identifier(char prefix, int n)
{
    char a[9];
    a[0] = prefix;
    itoa(n, a + 1, 10);
    emit(a);
}
static int expression(int min);
static void addressExpr(void)
{
    need("(");
    emit("(");
    while (!eq(")")) {
#ifdef EXTRA
        if (eq("pd")) {
            next();
            emit("pd(");
            addressExpr();
            emit(")");
            continue;
        }
        if (eq("display")) {
            next();
            need("[");
            emit("dget(");
            copy();
            need("]");
            emit(")");
            continue;
        }
#endif
        if (eq("arg")) {
            next();
            identifier('a', readnum());
        } else if (eq("index")) {
            subscripts++;
            next();
            need("(");
            emit("pcheck(ix(");
            if (expression(1) != INT32)
                error("non-integer index");
            need(",");
            emit(")-(");
            if (eq("-"))
                copy();
            copy();
            need(",");
            emit("),");
            copy();
            need(")");
            emit(")");
        } else
            copy();
    }
    emit(")");
    next();
}
static int variable(void)
{
    need("v");
    {
        int k = readnum();
        width = readnum();
        return k;
    }
}
static void compatible(int target, int src)
{
    if (target == src)
        return;
    if (target == INT32 || target > 3 || src > 3 || !src)
        error("incompatible numeric type");
}
static int call(void)
{
    Signature *sig;
    Parameter *p;
    int n, i, parens;
    need("call");
    n = readnum();
    if (n > functions)
        error("unknown procedure");
    sig = signatures + n;
    identifier('r', n);
    emit("(");
    parens = eq("(");
    if (parens)
        next();
    for (i = 0; i < sig->count; i++) {
        p = sig->args + i;
        if (i) {
            need(",");
            emit(",");
        }
        if (p->ref || p->tag > 3) {
            if (variable() != p->tag)
                error("parameter type");
            addressExpr();
        } else {
            emit(arguments[p->tag]);
            compatible(p->tag, expression(1));
            emit(")");
        }
    }
    if (parens)
        need(")");
    emit(")");
    return sig->result;
}
#ifdef EXTRA
#include "xops.h"
#endif
static int atom(void)
{
    int t;
    char literal[36];
#ifdef EXTRA
    if (eq("[")) {
        constructor();
        return 4;
    }
    if (eq("not")) {
        next();
        emit("!(");
        expression(2);
        emit(")");
        return 1;
    }
#endif
    if (eq("-") || eq("+")) {
        copy();
        return expression(5);
    }
    if (eq("(")) {
        copy();
        t = expression(1);
        need(")");
        emit(")");
        return t;
    }
    if (eq("call")) {
        t = call();
        if (!t)
            error("function required");
        return t;
    }
    if (eq("v")) {
        t = variable();
#ifdef EXTRA
        if (t == 4) {
            emit("(1+");
            addressExpr();
            emit(")");
            return 4;
        }
        if (t == 5)
            t = 1;
#endif
        if (t > 3)
            error("scalar expected");
        emit(loads[t]);
        addressExpr();
        emit(")");
        return t;
    }
    if (eq("eof")) {
        next();
        need("(");
        need("channel");
        emit("nfeof(");
        copy();
        emit(")");
        next();
        next();
        next();
        need(")");
        return INT32;
    }
    if (eq("maxint")) {
        emit("2147483647L");
        next();
        return INT32;
    }
    if (!digit(*token))
        error("numeric operand");
    strcpy(literal, token);
    next();
    if (eq(".")) {
        next();
        if (!digit(*token))
            error("decimal fraction");
        strcat(literal, ".");
        strcat(literal, token);
        next();
        emit(literal);
        return F64;
    }
    if (strlen(literal) > 10 || (strlen(literal) == 10 && strcmp(literal, "2147483647") > 0))
        error("integer overflow");
    strcat(literal, "L");
    emit(literal);
    return INT32;
}
static const char *operators[] = {
    "=", "<>", "<", ">", "<=", ">=", "+", "-", "*", "/", "div", "mod"};
static int expression(int min)
{
    int t, i, p, b;
#ifdef EXTRA
    int own = !collecting, at;
    if (own) {
        collecting = 1;
        offsetUsed = 0;
    }
    at = offsetUsed;
#endif
    if (++depth > 16)
        error("expression too deep");
    t = atom();
    for (;;) {
        for (i = 0; i < 12; i++)
            if (eq(operators[i]))
                break;
#ifdef EXTRA
        if (i == 12 && !eq("in")) {
            if (min <= 1 && (eq("and") || eq("or"))) {
                emit(eq("and") ? "&&" : "||");
                next();
                expression(1);
                t = 1;
                continue;
            }
            break;
        }
#else
        if (i == 12)
            break;
#endif
        p = i < 6 ? 1 : i < 8 ? 2 : 3;
        if (p < min)
            break;
#ifdef EXTRA
        if (t == 4 || i == 12) {
            p = i == 12 ? 1 : p;
            if (p < min)
                break;
            t = setop(at, i, t, p);
            continue;
        }
#endif
        if (i == 0)
            emit("==");
        else if (i == 1)
            emit("!=");
        else if (i == 9)
            emit("/(double)");
        else if (i == 10)
            emit("/");
        else if (i == 11)
            emit("%");
        else
            emit(token);
        next();
        b = expression(p + 1);
        if (i >= 10 && (t != 1 || b != 1))
            error("integer operands required");
        if (i < 6)
            t = 1;
        else if (i == 9 || b == 3)
            t = 3;
        else if (b > t)
            t = b;
    }
    depth--;
#ifdef EXTRA
    if (own) {
        collecting = 0;
        emit(offsetText);
    }
#endif
    return t;
}
static void assign(void)
{
    int t = variable(), n = width;
    emit("dst=");
    addressExpr();
    emit(";");
    need(":=");
#ifdef EXTRA
    if (t == 4) {
        emit("z30(dst,");
        if (expression(1) != 4)
            error("set assignment");
        emit(");");
        return;
    }
    if (t == 5)
        t = 1;
#endif
    if (t > 3) {
        if (variable() != t)
            error("record type mismatch");
        emit("copylen(");
        num(n);
        emit(");ncopy(dst,");
        addressExpr();
        emit(");");
    } else {
        emit(stores[t]);
        compatible(t, expression(1));
        emit(";");
        emit(writes[t]);
        emit("dst);");
    }
}
#ifndef EXTRA
static void fileop(void)
{
    int action = eq("reset")     ? 1
                 : eq("rewrite") ? 2
                 : eq("get")     ? 3
                 : eq("put")     ? 4
                 : eq("assign")  ? 5
                                 : 0;
    int base, n, i;
    next();
    need("(");
    need("channel");
    emit("nfsel(");
    copy();
    emit(");");
    base = readnum();
    next();
    n = readnum();
    if (action == 5) {
        need(",");
        if (*token != 39)
            error("path required");
        emit("nfname(0);");
        for (i = 1; token[i] != 39; i++) {
            emit("nfname(");
            num(token[i]);
            emit(");");
        }
        next();
    }
    if (action < 3) {
        emit("nfmode(");
        num(action);
        emit(");");
    }
    if (action == 1 || action == 3 || action == 4) {
        emit(action == 4 ? "nfput(" : "nfget(");
        num(base);
        emit(",");
        num(n);
        emit(");");
    }
    need(")");
}
/* Typed READ and WRITE share the exact same component buffer as
 * f^, GET and PUT. Structured values require identical layout tags. */
static void typedio(int reading)
{
    int id, base, t, n;
    need("channel");
    id = readnum();
    base = readnum();
    t = readnum();
    n = readnum();
    need(",");
    if (reading) {
        if (variable() != t)
            error("file component type");
        emit("nfcheck(");
        num(id);
        emit(");copylen(");
        num(n);
        emit(");ncopy(");
        addressExpr();
        emit(",");
        num(base);
        emit(");");
    } else if (t > 3) {
        if (variable() != t)
            error("file component type");
        emit("copylen(");
        num(n);
        emit(");ncopy(");
        num(base);
        emit(",");
        addressExpr();
        emit(");");
    } else {
        emit(stores[t]);
        compatible(t, expression(1));
        emit(";");
        emit(writes[t]);
        num(base);
        emit(");");
    }
    need(")");
    emit("nfsel(");
    num(id);
    emit(reading ? ");nfget(" : ");nfput(");
    num(base);
    emit(",");
    num(n);
    emit(");");
}
#endif
static void printvalues(void)
{
    int nl = eq("writeln"), reading = eq("read"), t, w, p;
    next();
    if (eq("(")) {
        next();
        for (;;) {
#ifndef EXTRA
            if (eq("channel") && !nl) {
                typedio(reading);
                return;
            }
#endif
            if (reading)
                error("typed file required");
            /* The destination must precede the expression in C. Capture
             * the expression until its promoted type is known. */
            offsetUsed = 0;
            collecting = 1;
            t = expression(1);
            collecting = 0;
            w = 0;
            p = 3;
            if (eq(":")) {
                next();
                w = readnum();
                if (eq(":")) {
                    next();
                    p = readnum();
                }
            }
            if (w > 255 || p > 9)
                error("numeric format");
            emit(t == INT32 ? "nl=" : "wx=");
            emit(offsetText);
            emit(t == INT32 ? ";pwset(&nl);pwprint(" : "; wfloat(");
            num(t == INT32 ? w : w * 10 + p);
            emit(");");
            if (!eq(","))
                break;
            next();
        }
        need(")");
    }
    if (nl)
        emit("putchar(10);");
}
static void stmt(void);
static void forloop(void)
{
    /* The PCC local namespace spans a whole function. Keep distinct
     * stack slots for each position and bound across nested calls. */
    int down, id = ++loop_id;
    next();
    if (variable() != INT32)
        error("integer control required");
    emit("{int");
    identifier('p', id);
    emit(";long");
    identifier('l', id);
    emit(";");
    identifier('p', id);
    emit("=");
    addressExpr();
    need(":=");
    emit(";nl=");
    if (expression(1) != 1)
        error("integer start");
    emit(";put2(&nl,");
    identifier('p', id);
    emit(");");
    identifier('l', id);
    emit("=");
    down = eq("downto");
    if (down)
        next();
    else
        need("to");
    if (expression(1) != 1)
        error("integer limit");
    need("do");
    emit(";if(gl(");
    identifier('p', id);
    emit(down ? ")>=" : ")<=");
    identifier('l', id);
    emit("){while(1){");
    stmt();
    /* Reload once after the body, which can use nl for its own work. */
    emit("nl=gl(");
    identifier('p', id);
    emit(");if(nl==");
    identifier('l', id);
    emit(")break;");
    emit(down ? "nl=nl-1L;" : "nl=nl+1L;");
    emit("put2(&nl,");
    identifier('p', id);
    emit(");}}}");
}
static void stmt(void)
{
    int loop;
    if (++stdepth > 12)
        error("statement nesting");
    if (eq("begin")) {
        next();
        while (!eq("end")) {
            stmt();
            if (eq(";"))
                next();
            else if (!eq("end"))
                error("semicolon expected");
        }
        next();
    } else if (eq("if") || eq("while")) {
        loop = eq("while");
        next();
        emit(loop ? "while(" : "if(");
        expression(1);
        need(loop ? "do" : "then");
        emit("){");
        stmt();
        emit("}");
        if (!loop && eq("else")) {
            next();
            emit("else {");
            stmt();
            emit("}");
        }
    } else if (eq("repeat")) {
        next();
        emit("do{");
        while (!eq("until")) {
            stmt();
            if (eq(";"))
                next();
            else if (!eq("until"))
                error("semicolon expected");
        }
        next();
        emit("}while(!(");
        expression(1);
        emit("));");
    } else if (eq("for"))
        forloop();
    else if (eq("v"))
        assign();
    else if (eq("call")) {
        call();
        emit(";");
    } else if (eq("read") || eq("write") || eq("writeln"))
        printvalues();
#ifdef EXTRA
    else if (eq("new") || eq("dispose"))
        allocation();
#else
    else if (eq("reset") || eq("rewrite") || eq("assign") || eq("close") || eq("get") ||
             eq("put"))
        fileop();
#endif
    else
        error("unsupported numeric statement");
    stdepth--;
}
static void routine(int n)
{
    Signature *sig = signatures + n;
    Parameter *p;
    int i;
    if (n) {
        while (eq("ref") || eq("val")) {
            p = sig->args + sig->count++;
            p->ref = eq("ref");
            next();
            p->tag = readnum();
            p->size = readnum();
            p->off = readnum();
        }
        need("result");
        sig->result = readnum();
        if (sig->result) {
            next();
            sig->offset = readnum();
        }
#ifdef EXTRA
        while (eq("routine")) {
            next();
            functions = readnum();
            routine(functions);
        }
#endif
        emit(ct[sig->result]);
        identifier('r', n);
        emit("(");
        for (i = 1; i <= sig->count; i++) {
            if (i > 1)
                emit(",");
            identifier('a', i);
        }
        emit(")");
        for (i = 1; i <= sig->count; i++) {
            emit("int");
            identifier('a', i);
            emit(";");
        }
    } else
        error("routine expected");
    need("frame");
    emit("{ int base,dst;");
    if (sig->result) {
        emit(ct[sig->result]);
        emit("result;");
    }
    emit("base=pnew(");
    copy();
    emit(");");

#ifdef EXTRA
    emit("dpush(");
    num(n * 9);
    emit(",base);");
    for (i = 0; i < sig->count; i++)
        if (sig->args[i].ref) {
            emit("dvar(");
            num(n * 9 + i + 1);
            emit(",");
            identifier('a', i + 1);
            emit(");");
        }
#endif
    for (i = 0; i < sig->count; i++) {
        p = sig->args + i;
        if (p->ref)
            continue;
        emit("copylen(");
        num(p->size);
        emit(");ncopy(base+");
        num(p->off);
        emit(",");
        identifier('a', i + 1);
        emit(");");
    }
    stmt();
    if (sig->result) {
        emit("result=");
        emit(loads[sig->result]);
        emit("base+");
        num(sig->offset);
        emit(");");
    }
#ifdef EXTRA
    emit("dpop(");
    num(n * 9);
    emit(");");
#endif
    if (n)
        emit("pdrop(base);");
    emit(sig->result ? "return result;}" : "return 0;}");
}
/* Bound each PCC tree independently, without splitting control flow.
 * Global storage has base zero, so these blocks need no hidden arguments. */
static void mainbody(void)
{
    int chunks = 0, i, size, budget;
    need("frame");
    size = readnum();
    need("begin");
    while (!eq("end")) {
        if (++chunks > 16)
            error("main block limit");
        emit("int");
        identifier('b', chunks);
        emit("(){int dst;");
        budget = 3;
        subscripts = 0;
        do {
            if (eq("while") || eq("for") || eq("if"))
                budget = 1;
            stmt();
            if (eq(";"))
                next();
            else if (!eq("end"))
                error("semicolon expected");
        } while (--budget && subscripts < 4 && !eq("end") && !eq("for") && !eq("while") &&
                 !eq("if"));
        emit("return 0;}");
    }
    next();
    emit("int pasbody(){pnew(");
    num(size);
    emit(");");
#ifdef EXTRA
    emit("xsinit(0);");
#endif
    if (functions)
        emit("startargs(16);");
    for (i = 1; i <= chunks; i++) {
        identifier('b', i);
        emit("();");
    }
    emit("return 0;}");
}
static void process(void)
{
    while (eq("routine")) {
        next();
        functions = readnum();
        routine(functions);
    }
    need("main");
    mainbody();
}
