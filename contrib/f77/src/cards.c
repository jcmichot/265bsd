/* Adaptation of fixed-card acquisition for the V7 compiler's lex.c.
 * The semantic lexer (including Hollerith and quote handling) is not
 * replaced by this layer. Preserve blanks and the exact 66-column body.
 * Historical variable-length tab and ampersand forms are deferred. */
#include "cards.h"

void f77_card_init(F77Card *card)
{
    card->line = 0;
    card->label = 0;
    card->started = 0;
    card->body[0] = 0;
}

int f77_card_next(F77Card *card, F77Read read_byte, void *context)
{
    char header[6];
    unsigned char column, i, nonblank, continuation, incompatible;
    int c;

    for (;;) {
        column = 0;
        incompatible = 0;
        for (i = 0; i < 6; ++i)
            header[i] = ' ';
        for (i = 0; i < F77_BODY; ++i)
            card->body[i] = ' ';
        card->body[F77_BODY] = 0;

        /* Read through the end even when card sequence numbers follow
         * column 72. Saturation prevents wrap for arbitrary long lines. */
        while ((c = read_byte(context)) >= 0 && c != '\n') {
            if (c == '\r') {
                c = read_byte(context);
                if (c == '\n' || c < 0)
                    break;
                incompatible = 1;
            }
            if (column < 72) {
                if (c == '\t' || c == 0)
                    incompatible = 1;
                if (column < 6)
                    header[column] = (char)c;
                else
                    card->body[column - 6] = (char)c;
                ++column;
            }
        }
        if (c < -1)
            return F77_IO_ERROR;
        if (!column && c == -1)
            return F77_EOF;
        ++card->line;

        /* V7 recognizes C, c and * as comment cards. */
        if (header[0] == 'C' || header[0] == 'c' || header[0] == '*')
            continue;
        if (incompatible || header[0] == '&')
            return F77_UNSUPPORTED;

        continuation = header[5] != ' ' && header[5] != '0';
        card->label = 0;
        for (i = 0; i < 5; ++i) {
            if (header[i] == ' ')
                continue;
            if (header[i] < '0' || header[i] > '9' || continuation)
                return F77_BAD_LABEL;
            card->label = card->label * 10UL + (header[i] - '0');
        }
        nonblank = 0;
        for (i = 0; i < F77_BODY; ++i)
            if (card->body[i] != ' ')
                nonblank = 1;
        if (continuation) {
            if (!card->started)
                return F77_ORPHAN;
            return F77_CONTINUE;
        }
        if (!nonblank && !card->label)
            continue;
        card->started = 1;
        return F77_INITIAL;
    }
}
