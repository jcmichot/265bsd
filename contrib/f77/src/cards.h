#ifndef F77_CARDS_H
#define F77_CARDS_H

/* Fixed source form: one card, no allocation, no dependence on stdio.
 * A reader returns a byte 0..255, -1 for EOF, -2 for an I/O error. */
#define F77_EOF 0
#define F77_INITIAL 1
#define F77_CONTINUE 2
#define F77_BAD_LABEL -1
#define F77_ORPHAN -2
#define F77_IO_ERROR -3
#define F77_UNSUPPORTED -4
#define F77_BODY 66

typedef int (*F77Read)(void *context);

typedef struct {
    unsigned long line;
    unsigned long label;
    unsigned char started;
    char body[F77_BODY + 1];
} F77Card;

void f77_card_init(F77Card *card);
int f77_card_next(F77Card *card, F77Read read_byte, void *context);
#endif
