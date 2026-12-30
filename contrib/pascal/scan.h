/* Sequential source passes. Keep source lines for the diagnostics of the
 * next pass and never rescan the contents of quoted strings as keywords. */
#include "passio.h"
#include <stdlib.h>
#include <setjmp.h>
#define line srcLine
#define emit emitText
#define block nestingBlock
#define name readName
#define error sourceError
static PassInput input;
static PassOutput dest;
static jmp_buf bad;
static int ch, line = 1, start, output_line = 1;
static char token[132];
static void error(const char *msg)
{
#ifdef PASCAL_X80
    outs("line ");
    os->decimal(start);
    outs(" ");
#else
    fprintf(stderr, "line %d ", start);
#endif
    pass_error(msg);
    longjmp(bad, 1);
}
static int eq(const char *s) { return !strcmp(token, s); }
static int digit(int c) { return c >= '0' && c <= '9'; }
static int alpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static void advance(void)
{
    if (ch == 10)
        line++;
    ch = in_byte(&input);
}
static void next(void)
{
    int n = 0, c;
    for (;;) {
        while (ch >= 0 && ch <= 32)
            advance();
        start = line;
        /* A left parenthesis is also the first byte of a Pascal comment. */
        if (ch == '(') {
            advance();
            if (ch != '*') {
                strcpy(token, "(");
                return;
            }
            advance();
            for (;;) {
                if (ch < 0)
                    error("unclosed comment");
                c = ch;
                advance();
                if (c == '*' && ch == ')')
                    break;
            }
            advance();
            continue;
        }
        if (ch != '{')
            break;
        while (ch >= 0 && ch != '}')
            advance();
        if (ch < 0)
            error("unclosed comment");
        advance();
    }
    if (ch < 0) {
        token[0] = 0;
        return;
    }
    c = ch;
    advance();
    if (alpha(c) || digit(c)) {
        for (;;) {
            if (n >= 15)
                error("long identifier or number");
            token[n++] = c >= 'A' && c <= 'Z' ? c + 32 : c;
            if (!digit(ch) && !(alpha(token[0]) && alpha(ch)))
                break;
            c = ch;
            advance();
        }
    } else if (c == 39) {
        token[n++] = 39;
        for (;;) {
            if (n >= 130 || ch < 32)
                error("bad string");
            c = ch;
            token[n++] = c;
            advance();
            if (c == 39) {
                if (ch != 39)
                    break;
                token[n++] = ch;
                advance();
            }
        }
    } else {
        token[n++] = c;
        if ((c == '.' && ch == '.') || ((c == ':' || c == '<' || c == '>') && ch == '=') ||
            (c == '<' && ch == '>')) {
            token[n++] = ch;
            advance();
        }
    }
    token[n] = 0;
}
static void need(const char *s)
{
    if (!eq(s))
        error(s);
    next();
}
#ifdef CAPTURE_OFFSET
/* An indexed designator can designate a scalar or a whole record.
 * Delay its offset until the final field type is known. */
#ifdef EXTRA
static char offsetText[512];
#else
static char offsetText[800];
#endif
static unsigned offsetUsed;
static int collecting;
#endif
static void emit(const char *s)
{
#ifdef CAPTURE_OFFSET
    if (collecting) {
        unsigned n = strlen(s);
        if (offsetUsed + n + 2 > sizeof(offsetText))
            error("index expression too long");
        memcpy(offsetText + offsetUsed, s, n);
        offsetUsed += n;
        offsetText[offsetUsed++] = ' ';
        offsetText[offsetUsed] = 0;
        return;
    }
#endif
    while (output_line < start) {
        if (!out_byte(&dest, 10))
            error("output");
        output_line++;
    }
    if (!out_bytes(&dest, s, strlen(s)) || !out_byte(&dest, 32))
        error("output");
}
static void copy(void)
{
    if (!*token)
        error("unexpected EOF");
    emit(token);
    next();
}
static void num(int n)
{
    char b[7];
    int i = 6;
    b[i] = 0;
    if (n < 0)
        error("invalid number");
    do {
        b[--i] = '0' + n % 10;
        n /= 10;
    } while (n);
    emit(b + i);
}
static void process(void);
static int translate(void)
{
    if (setjmp(bad))
        return 0;
    advance();
    next();
    process();
    return !*token;
}
#include "entry.h"
