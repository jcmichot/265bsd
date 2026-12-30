#include "abi.h"
#include <stdlib.h>
extern Xapi *os;
#define vol (*os->volume)
#ifdef LONG_ARGS
void arg_put(u8);
void arg_print(const char *);
#define putchar(c) arg_put(c)
#define outs(s) arg_print(s)
#else
#define putchar(c) os->put(c)
#define outs(s) os->print(s)
#endif
void puts80(const char *s);
void dec80(u32 n,u8 width);
int program(int argc, char **argv);
