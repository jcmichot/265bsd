/* Berkeley pi grammar driver. On each shift, stream the validated token
 * and any literal spelling to the separate semantic pass. */
#include "passio.h"
#include "tokens.h"
#include <stdlib.h>
#include "tables.h"

static PassInput input;
static PassOutput dest;
#define FIRST_PASS
#include "diagnose.h"
#define DIAGNOSE()                                                                             \
    do {                                                                                       \
        if (!reported)                                                                         \
            diagnostic("syntax");                                                              \
    } while (0)
static int reported;
static int ch;
static char word[64];
static const char *keywords[] = {KEYWORDS};
static unsigned char *stack;
static unsigned top, available;
#ifdef PASCAL_X80
#include "fastalloc.h"
#endif
static int grow(void)
{
#ifdef PASCAL_X80
    unsigned char *p = fastalloc(128);
    if (!p)
        return 0;
    if (!available)
        stack = p;
#else
    unsigned char *p = realloc(stack, available + 128);
    if (!p)
        return 0;
    stack = p;
#endif
    available += 128;
    return 1;
}
static const char punctuation[] = "();.,:=+-*[]<>";

static int letter(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static int digit(int c) { return c >= '0' && c <= '9'; }
static void advance(void)
{
    if (ch == 10)
        srcline++;
    ch = in_byte(&input);
}

/* Strip comments, fold identifiers, preserve literal case and doubled quotes. */
static int scan(void)
{
    unsigned i = 0;
    for (;;) {
        while (ch == ' ' || ch == 9 || ch == 10 || ch == 13)
            advance();
        if (ch != '{')
            break;
        do
            advance();
        while (ch >= 0 && ch != '}');
        if (ch < 0)
            return -1;
        advance();
    }
    if (ch < 0)
        return ch == -1 ? T_EOF : -1;
    if (letter(ch)) {
        do {
            if (i >= 15)
                return -1;
            word[i++] = ch >= 'A' && ch <= 'Z' ? ch + 32 : ch;
            advance();
        } while (letter(ch) || digit(ch));
        word[i] = 0;
        if (!strcmp(word, "program"))
            return T_YPROG;
        if (!strcmp(word, "begin"))
            return T_YBEGIN;
        if (!strcmp(word, "end"))
            return T_YEND;
        if (!strcmp(word, "var"))
            return T_YVAR;
        for (i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++)
            if (!strcmp(word, keywords[i]))
                return T_YIF + i;
        return T_YID;
    }
    if (digit(ch)) {
        while (ch == '0')
            advance();
        while (digit(ch)) {
            if (i >= 5)
                return -1;
            word[i++] = ch;
            advance();
        }
        if (!i)
            word[i++] = '0';
        word[i] = 0;
        return i == 5 && strcmp(word, "32767") > 0 ? -1 : T_YINT;
    }
    if (ch == 39) {
        advance();
        for (;;) {
            if (ch == 39) {
                advance();
                if (ch != 39)
                    break;
            }
            if (ch < 32 || ch > 126 || i >= 63)
                return -1;
            word[i++] = ch;
            advance();
        }
        word[i] = 0;
        return T_YSTRING;
    }
    for (i = 0; punctuation[i]; i++)
        if (ch == punctuation[i]) {
            advance();
            if (i == 3 && ch == '.') {
                advance();
                return T_YDOTDOT;
            }
            return T_LP + i;
        }
    return -1;
}

/* Retain spelling only for identifiers, constants and literal strings. */
static int shift_token(int t)
{
    if (!location() || !out_byte(&dest, t))
        return 0;
    return t > T_YSTRING || out_bytes(&dest, word, strlen(word) + 1);
}

/* Positive entries shift, negative entries reduce. Zero is a syntax error. */
static int action(int symbol)
{
    unsigned i = offsets[stack[top]];
    while (rows[i] != 255) {
        if ((rows[i] & 127) == symbol)
            return rows[i] > 127 ? -(int)rows[i + 1] : rows[i + 1];
        i += 2;
    }
    return 0;
}
static int translate(void)
{
    int t, a, r, errors = 0;
#ifdef PASCAL_X80
    fastinit();
#endif
    if (!grow())
        return 0;
    stack[0] = 0;
    advance();
    t = scan();
    while (t >= 0) {
        if (stack[top] == FINAL && t == T_EOF)
            return !errors && out_byte(&dest, 0);
        a = action(t);
        if (!a) {
            /* Panic recovery: discard the bad statement, then pop to a
             * state where a separator can continue the surrounding list. */
            diagnostic("syntax error");
            reported = 1;
            if (++errors >= 8 || t == T_EOF)
                return 0;
            while (t > 0 && t != T_SEMI)
                t = scan();
            if (t <= 0)
                return 0;
            while (top && !action(T_SEMI))
                top--;
            if (!top)
                return 0;
            continue;
        }
        if (a < 0) {
            r = (-a - 1) * 2;
            top -= reduce_by[r];
            a = action(reduce_by[r + 1]);
            if (a <= 0)
                return 0;
        } else {
            if (!shift_token(t))
                return 0;

            t = scan();
        }
        if (top + 1 == available && !grow())
            return 0;
        stack[++top] = a - 1;
    }
    return 0;
}

#define PASS_MESSAGE "PARSE OK"
#include "entry.h"
