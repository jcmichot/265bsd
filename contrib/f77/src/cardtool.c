/* Diagnostic executable for the first native pass, not a compiler.
 * Host and x80 run the same card reader and emit the same record format. */
#include "cards.h"
#ifdef F77_X80
#include "v7input.h"
static int input_byte(void *context)
{
    unsigned char byte;
    int result;
    (void)context;
    result = readInput(&byte, 1);
    /* Separate returns avoid cc65's mixed signed/unsigned ternary
     * code generation: EOF must be 0xffff, not 0x00ff. */
    if (result == 1)
        return (int)byte;
    if (result == 0)
        return -1;
    return -2;
}
#define emit(c) putchar(c)
#define say(s) outs(s)
#else
#include <stdio.h>
static int input_byte(void *context)
{
    FILE *input = context;
    int c = fgetc(input);
    return c == EOF ? (ferror(input) ? -2 : -1) : c;
}
#define emit(c) putchar(c)
#define say(s) fputs(s, stdout)
#endif

static F77Card card;

/* Decimal labels are always five columns, including unlabelled cards.
 * Avoid printf and a variadic runtime on the target. */
static void emit_label(unsigned long value)
{
    unsigned long place = 10000UL;
    while (place) {
        emit('0' + (int)(value / place));
        value %= place;
        place /= 10;
    }
}

static int scan(void *input)
{
    int kind;
    unsigned char i;
    f77_card_init(&card);
    while ((kind = f77_card_next(&card, input_byte, input)) > 0) {
        emit(kind == F77_INITIAL ? 'I' : 'C');
        emit(' ');
        emit_label(card.label);
        emit(' ');
        for (i = 0; i < F77_BODY; ++i)
            emit(card.body[i]);
        emit('\n');
    }
    if (kind < 0) {
        say("f77card: ");
        switch (kind) {
        case F77_BAD_LABEL: say("invalid label"); break;
        case F77_ORPHAN: say("orphan continuation"); break;
        case F77_IO_ERROR: say("read error"); break;
        default: say("unsupported source form"); break;
        }
        emit('\n');
        return 2;
    }
    return 0;
}

#ifdef F77_X80
int program(int argc, char **argv)
{
    source = available = indexIn = 0;
    position = limit = 0;
    if (argc != 2 || !openInput(argv[1])) {
        puts80("usage: f77card file.f (readable V7 file)");
        return 2;
    }
    return scan(0);
}
#else
int main(int argc, char **argv)
{
    FILE *input;
    int rc;
    if (argc != 2 || !(input = fopen(argv[1], "rb"))) {
        fputs("usage: f77card file.f\n", stderr);
        return 2;
    }
    rc = scan(input);
    fclose(input);
    return rc;
}
#endif
