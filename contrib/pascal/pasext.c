/* Normalize declarations before layout. Alternatives restart at the
 * same offset. A nested record owns its own variant domain. */
#define PASS_MESSAGE "EXT OK"
#include "scan.h"
static int level;
static char labels[64][16];
static void recordpart(void);
static void fields(void)
{
    while (!eq("end") && !eq(")") && !eq("case")) {
        if (eq("record"))
            recordpart();
        else
            copy();
    }
}
static void recordpart(void)
{
    char label[16];
    int i, n = 0;
    if (++level > 6)
        error("variant depth");
    copy();
    fields();
    if (eq("case")) {
        next();
        if (!alpha(*token))
            error("tag expected");
        strcpy(label, token);
        next();
        if (eq(":")) {
            emit(label);
            copy();
            copy();
            emit(";");
        }
        need("of");
        emit("zzunion ;");
        while (!eq("end")) {
            for (;;) {
                if ((!digit(*token) && !alpha(*token)) || n == 64)
                    error("variant label");
                for (i = 0; i < n; i++)
                    if (eq(labels[i]))
                        error("duplicate variant");
                strcpy(labels[n++], token);
                next();
                if (!eq(","))
                    break;
                next();
            }
            need(":");
            need("(");
            emit("zzarm ;");
            fields();
            need(")");
            emit(";");
            if (eq(";"))
                next();
            else if (!eq("end"))
                error("variant separator");
        }
    }
    need("end");
    emit("end");
    level--;
}
static void process(void)
{
    int lo;
    (void)num;
    while (*token) {
        if (eq("record"))
            recordpart();
        else if (eq("set")) {
            next();
            need("of");
            if (alpha(*token)) {
                next();
                emit("zzbits");
                continue;
            }
            if (!digit(*token) || strlen(token) > 3)
                error("set bounds required");
            lo = atoi(token);
            next();
            need("..");
            if (!digit(*token) || strlen(token) > 3 || atoi(token) > 255 || atoi(token) < lo)
                error("set domain");
            next();
            emit("zzbits");
        } else if (eq("nil")) {
            emit("0");
            next();
        } else
            copy();
    }
}
