/* Rewrite CASE as a chain of branches. A private scalar holds each
 * selector, including selectors with function calls and side effects. */
#define PASS_MESSAGE "FLOW OK"
#include "scan.h"
static int firstLabel, parents[9], scopeDepth;
static int labels[40], defined[40], nl, level;
static int label(int def)
{
    int i, n;
    if (!digit(*token))
        error("numeric label expected");
    n = atoi(token);
    for (i = firstLabel; i < nl; i++)
        if (labels[i] == n)
            break;
    if (def < 0) {
        if (i < nl || nl == 40)
            error("duplicate or excessive labels");
        labels[nl] = n;
        defined[nl++] = 0;
    } else {
        if (i == nl)
            error("undeclared label");
        if (def && defined[i])
            error("duplicate label");
        if (def)
            defined[i] = 1;
    }
    next();
    return n;
}
static char *selectors[] = {"zzcasea", "zzcaseb", "zzcasec", "zzcased"};
static void stmt(void);
static int stop(void) { return !*token || eq(";") || eq("end") || eq("else") || eq("until"); }
static void series(const char *last)
{
    while (!eq(last)) {
        if (!*token)
            error("unfinished block");
        stmt();
        if (eq(";"))
            copy();
        else if (!eq(last))
            error("semicolon expected");
    }
    copy();
}
/* Retain outer alternatives while parsing nested CASE statements. */
static int parentsCase[4];
static long alternatives[256];
static int usedCases;
static void checkCase(int sign)
{
    int i;
    long n;
    if (!digit(*token))
        return;
    n = sign * atol(token);
    for (i = parentsCase[level - 1]; i < usedCases; i++)
        if (alternatives[i] == n)
            error("duplicate CASE value");
    if (usedCases == 256)
        error("CASE storage");
    alternatives[usedCases++] = n;
}
static void branch(void)
{
    char *sel;
    int first = 1, sign;
    if (level == 4)
        error("CASE nesting");
    parentsCase[level] = usedCases;
    sel = selectors[level++];
    next();
    emit("begin");
    emit(sel);
    emit(":= zzf0 (");
    while (!eq("of"))
        copy();
    next();
    emit(") ;");
    while (!eq("end")) {
        if (!first)
            emit("else");
        if (eq("otherwise") || eq("else")) {
            next();
            if (eq(":"))
                next();
            stmt();
            if (eq(";"))
                next();
            break;
        }
        first = 0;
        emit("if");
        for (;;) {
            emit("(");
            emit(sel);
            emit("= zzf0 (");
            sign = eq("-") ? -1 : 1;
            if (eq("-") || eq("+"))
                copy();
            checkCase(sign);
            copy();
            emit(") )");
            if (!eq(","))
                break;
            next();
            emit("or");
        }
        need(":");
        emit("then begin");
        stmt();
        emit("end");
        if (eq(";"))
            next();
        else if (!eq("end"))
            error("CASE separator");
    }
    need("end");
    emit("end");
    level--;
    usedCases = parentsCase[level];
}
static int nesting;
static void stmt(void)
{
    int n;
    if (++nesting > 20)
        error("statement nesting");
    if (digit(*token)) {
        n = label(1);
        need(":");
        emit("zzp98 (");
        num(n);
        emit(") ;");
    }
    if (eq("goto")) {
        next();
        n = label(0);
        emit("zzp99 (");
        num(n);
        emit(")");
    } else if (eq("case"))
        branch();
    else if (eq("begin")) {
        copy();
        series("end");
    } else if (eq("repeat")) {
        copy();
        series("until");
        while (!stop())
            copy();
    } else if (eq("if")) {
        while (!eq("then"))
            copy();
        copy();
        stmt();
        if (eq("else")) {
            copy();
            stmt();
        }
    } else if (eq("for") || eq("while") || eq("with")) {
        while (!eq("do"))
            copy();
        copy();
        stmt();
    } else if (!stop()) {
#ifdef PROFILE
        emit("begin zzp80 (");
        num(start);
        emit(") ;");
#endif
        while (!stop())
            copy();
#ifdef PROFILE
        emit("end");
#endif
    }
    nesting--;
}
static void process(void)
{
    int i, uses = 0;
    /* An initial scan avoids allocating selector slots in ordinary programs. */
    while (*token) {
        if (eq("case"))
            uses = 1;
        next();
    }
    input.offset = input.cursor = input.count = 0;
    ch = 0;
    line = 1;
    advance();
    next();
    while (*token) {
        /* Open each label namespace at the heading. Put CASE temporaries
         * before any nested routine, never after the routine definitions. */
        if (eq("program") || eq("procedure") || eq("function")) {
            if (eq("program")) {
                copy();
                copy();
                if (eq(";"))
                    emit("(output)");
            }
            while (!eq(";")) {
                if (eq("(")) {
                    while (!eq(")"))
                        copy();
                }
                copy();
            }
            copy();
            if (eq("forward")) {
                copy();
                need(";");
                emit(";");
                continue;
            }
            if (scopeDepth >= 8)
                error("routine nesting");
            parents[scopeDepth++] = firstLabel;
            firstLabel = nl;
            if (uses)
                emit("var zzcasea,zzcaseb,zzcasec,zzcased : integer ;");
        } else if (eq("label")) {
            next();
            for (;;) {
                label(-1);
                if (!eq(","))
                    break;
                next();
            }
            need(";");
        } else if (eq("begin")) {
            if (!scopeDepth)
                error("missing program heading");
            stmt();
            for (i = firstLabel; i < nl; i++)
                if (!defined[i])
                    error("label never defined");
            nl = firstLabel;
            firstLabel = parents[--scopeDepth];
        } else
            copy();
    }
}
