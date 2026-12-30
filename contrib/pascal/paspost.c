/* Translate the typed scalar operations after pasgen. Only the reserved
 * intrinsic calls are rewritten. All other C is streamed unchanged. */
#include "passio.h"
#include <setjmp.h>
#include "widecode.h"
static PassInput input;
static PassOutput dest;
static jmp_buf bad;
static int c, depth;
static char widetypes[48];
static void takechar(void) { c = in_byte(&input); }
static void outstr(const char *s)
{
    if (!out_bytes(&dest, s, strlen(s)))
        longjmp(bad, 1);
}
static void raw(void)
{
    if (!out_byte(&dest, c))
        longjmp(bad, 1);
    takechar();
}
static void segment(int stop);
static int readindex(void)
{
    int i = 0;
    while (c == '(')
        takechar();
    while (c >= 48 && c <= 57) {
        i = i * 10 + c - 48;
        takechar();
    }
    if (i >= 48 || c != ')')
        longjmp(bad, 1);
    takechar();
    return i;
}
static void widevar(int i)
{
    outstr("vw");
    if (i >= 10)
        out_byte(&dest, 48 + i / 10);
    out_byte(&dest, 48 + i % 10);
}
static void operation(void)
{
    int code;
    takechar();
    code = c - '0';
    takechar();
    code = 10 * code + c - '0';
    takechar();
    if (c != '(' || code < 0 || code > 99)
        longjmp(bad, 1);
    takechar();
    switch (code) {
    case 60:
    case 61:
    case 62:
    case 63:
        widevar(readindex());
        takechar();
        if (code & 1) {
            outstr(" = ");
            segment(')');
        }
        break;
    case 64:
    case 40:
        outstr(code == 64 ? "wn=" : "wx=");
        segment(',');
        outstr(code == 64 ? ";\nwprint(" : ";\nwfloat(");
        segment(')');
        outstr(")");
        break;
    case 65:
        outstr("((long)");
        segment(')');
        outstr(")");
        break;
    case 66:
        outstr("((long)");
        segment(',');
        outstr("*10000L+");
        segment(')');
        outstr(")");
        break;
    case 67:
        outstr("wread();\n");
        widevar(readindex());
        takechar();
        outstr("=wx");
        break;
    case 68:
        outstr("((float)");
        segment(')');
        outstr(")");
        break;
    case 69:
        segment(')');
        outstr(";");
        break;
    case 43:
        outstr("((double)");
        segment(')');
        outstr(")");
        break;
    case 41:
    case 42:
    case 44:
    case 45:
    case 46:
    case 47:
        outstr("((double)(");
        segment(',');
        outstr(code == 41 || code == 44 ? ")+("
               : code == 45             ? ")-("
               : code == 46             ? ")*("
                                        : ")/(");
        segment(')');
        outstr("))");
        break;
    case 51:
        outstr("wsquare(");
        segment(')');
        outstr(")");
        break;
    case 50:
        outstr("wroot(");
        segment(')');
        outstr(")");
        break;
    case 58:
    case 59:
        outstr("((int)(");
        segment(')');
        outstr(code == 58 ? "+0.5))" : "))");
        break;
    default:
        outstr("z");
        if (code > 9)
            out_byte(&dest, 48 + code / 10);
        out_byte(&dest, 48 + code % 10);
        outstr("(");
        segment(')');
        outstr(")");
    }
}
static void segment(int stop)
{
    int nesting = 0;
    if (++depth > 36)
        longjmp(bad, 1);
    while (c >= 0) {
        if (!nesting && c == stop)
            break;
        if (c == 'z')
            operation();
        else {
            if (c == '(')
                nesting++;
            if (c == ')')
                nesting--;
            raw();
        }
    }
    if (c != stop)
        longjmp(bad, 1);
    if (stop >= 0)
        takechar();
    depth--;
}
static int translate(void)
{
    int wide = 0, fmt = 0, readreal = 0, roots = 0, square = 0, code;
    if (setjmp(bad))
        return 0;
    while ((c = in_byte(&input)) >= 0)
        if (c == 'z') {
            code = in_byte(&input) - 48;
            c = in_byte(&input);
            if (c < 48 || c > 57)
                continue;
            code = code * 10 + c - 48;
            if (code >= 60 && code <= 69)
                wide = 1;
            if ((code >= 60 && code <= 63) || code == 67) {
                takechar();
                widetypes[readindex()] = code <= 61 ? 1 : 2;
            }
            if (code == 40)
                fmt = 1;
            if (code == 67)
                readreal = 1;
            if (code == 50)
                roots = 1;
            if (code == 51)
                square = 1;
        }
    input.offset = input.count = input.cursor = 0;
    takechar();
    if (!wide) {
        while (c >= 0)
            raw();
        return 1;
    }
    for (code = 0; code < 48; code++)
        if (widetypes[code]) {
            outstr(widetypes[code] == 1 ? "long " : "double ");
            widevar(code);
            outstr(";\n");
        }
    outstr(wideout);
    if (fmt)
        outstr(widefmt);
    if (readreal)
        outstr(widein);
    if (roots)
        outstr("double wroot(x)\ndouble x;\n{double r;int i;if(x<=0.0)return "
               "0.0;r=x;i=0;while(i<32){r=(r+x/r)*0.5;i=i+1;}return r;}\n");
    if (square)
        outstr("double wsquare(x)\ndouble x;\n{return x*x;}\n");
    segment(-1);
    return 1;
}
#define PASS_MESSAGE "POST OK"
#include "entry.h"
