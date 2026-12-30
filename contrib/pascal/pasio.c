/* Lower file operations to a small runtime with numbered text channels.
 * Ordinary console WRITE stays on the small WIP6 output path. */
#define PASS_MESSAGE "IO OK"
#define SIMPLE_LAYOUT
static int complex_layout;
#include "scan.h"
static char files[4][16], chars[32][16], args[600], last[16];
static int nf, nc, binary[5];
static void fetch(int f)
{
    emit(files[f - 1]);
    emit(binary[f] == 1 ? ":= zzc93(" : ":= zzf90(");
    num(f);
    emit(")");
}
static void saveitem(int f)
{
    emit(binary[f] == 1 ? "zzp94(" : "zzp92(");
    num(f);
    emit(",");
    emit(files[f - 1]);
    emit(")");
}
static int channel(void)
{
    int i;
    for (i = 0; i < nf; i++)
        if (eq(files[i]))
            return i + 1;
    return 0;
}
static int ischar(void)
{
    int i;
    for (i = 0; i < nc; i++)
        if (eq(chars[i]))
            return 1;
    return *token == 39;
}
static int bufferref(void)
{
    int f = channel();
    unsigned char c;
    return f && binary[f] && ch == 32 &&
           in_read_at(&input, input.offset - input.count + input.cursor, &c, 1) && c == 94;
}
static void argument(void)
{
    int d = 0;
    args[0] = 0;
    while (*token) {
        if (!d && (eq(")") || eq(",") || eq(":")))
            break;
        if (eq("(") || eq("["))
            d++;
        if (eq(")") || eq("]"))
            d--;
        if (strlen(args) + strlen(token) > 595)
            error("IO expression");
        strcat(args, token);
        strcat(args, " ");
        if (bufferref())
            next();
        next();
    }
    if (!args[0])
        error("IO argument");
}
static void selectch(int f)
{
    emit("zzp10 (");
    num(f);
    emit(") ;");
}
static void transfer(void)
{
    int inputop = eq("read") || eq("readln"), nl = eq("readln") || eq("writeln");
    int f = 0, c, brackets, i;
    next();
    brackets = eq("(");
    if (brackets) {
        next();
        f = bufferref() ? 0 : channel();
        if (f) {
            next();
            if (eq(","))
                next();
        }
    }
    emit("begin");
    if (f)
        selectch(f);
    while (brackets && !eq(")")) {
        c = ischar();
        if (f && binary[f]) {
            if (nl)
                error("no lines in typed file");
            argument();
            if (inputop) {
                emit(args);
                emit(":=");
                emit(files[f - 1]);
                emit(";");
                fetch(f);
            } else {
                emit(files[f - 1]);
                emit(":=");
                emit(args);
                emit(";");
                saveitem(f);
            }
            emit(";");
        } else if (inputop) {
            argument();
            emit(args);
            emit(c ? ":= zzc15 (0) ;" : ":= zzf16 (0) ;");
        } else if (f && *token == 39) {
            for (i = 1; token[i + 1]; i++) {
                if (token[i] == 39)
                    i++;
                emit("zzp14 (");
                num(token[i]);
                emit(",0) ;");
            }
            next();
        } else {
            argument();
            if (eq(":") || f) {
                emit(c ? "zzp14 (" : "zzp13 (");
                emit(args);
                emit(",");
                if (eq(":")) {
                    next();
                    argument();
                    emit(args);
                } else
                    emit("0");
                emit(") ;");
            } else {
                emit("write (");
                emit(args);
                emit(") ;");
            }
        }
        if (!eq(","))
            break;
        next();
    }
    if (brackets)
        need(")");
    if (nl)
        emit(inputop ? "zzp17 (0) ;" : f ? "zzp14 (10,0) ;" : "writeln ;");
    if (f)
        selectch(0);
    emit("end");
}
static void process(void)
{
    int f, op, i;
    while (*token) {
        if (eq("type") || eq("array") || eq("record") || eq("^") ||
            eq("with") || eq("nil") || eq("new") || eq("dispose") ||
            eq("procedure") || eq("function") || eq("const") || eq("file"))
            complex_layout = 1;
        if (eq("get") || eq("put")) {
            op = eq("get");
            next();
            need("(");
            f = channel();
            if (!f || !binary[f])
                error("typed file expected");
            next();
            need(")");
            if (op)
                fetch(f);
            else
                saveitem(f);
        } else if ((f = channel()) && binary[f]) {
            copy();
            need("^");
        } else if (eq("write") || eq("writeln") || eq("read") || eq("readln"))
            transfer();
        else if (eq("reset") || eq("rewrite") || eq("close") || eq("assign")) {
            op = eq("reset") ? 1 : eq("rewrite") ? 2 : eq("assign") ? 3 : 0;
            next();
            need("(");
            f = channel();
            if (!f)
                error("text file expected");
            next();
            emit("begin");
            selectch(f);
            if (eq(",") || op == 3) {
                need(",");
                if (*token != 39)
                    error("literal filename expected");
                emit("zzp11 (0) ;");
                for (i = 1; token[i + 1]; i++) {
                    emit("zzp11 (");
                    num(token[i]);
                    emit(") ;");
                }
                next();
            }
            if (op != 3) {
                emit("zzp12 (");
                num(op);
                emit(") ;");
            }
            selectch(0);
            if (op == 1 && binary[f])
                fetch(f);
            emit("end");
            need(")");
        } else if (eq("eof") || eq("eoln")) {
            op = eq("eof");
            next();
            if (eq("(")) {
                next();
                if (!channel() && !eq("input"))
                    error("file expected");
                f = channel();
                emit(binary[f] ? "zzb91 (" : op ? "zzb18 (" : "zzb19 (");
                num(f);
                next();
                need(")");
            } else
                emit(op ? "zzb18 (0" : "zzb19 (0");
            emit(")");
        } else if (eq(":")) {
            copy();
            if (eq("text") || eq("file")) {
                if (nf == 4)
                    error("file limit");
                strcpy(files[nf++], last);
                if (eq("file")) {
                    next();
                    need("of");
                    if (!eq("char") && !eq("integer"))
                        error("file component");
                    binary[nf] = eq("char") ? 1 : 2;
                }
                next();
                emit(binary[nf] == 1 ? "char" : "integer");
            } else if (eq("char") && nc < 32)
                strcpy(chars[nc++], last);
        } else {
            if (alpha(*token))
                strcpy(last, token);
            copy();
        }
    }
}
