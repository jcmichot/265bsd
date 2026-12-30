#include "abi.h"
#include <stdlib.h>
extern Xapi *os;
#define vol (*os->volume)
#define putchar(c) os->put(c)
#define outs(s) os->print(s)
void puts80(const char *s);
void dec80(u32 n,u8 width);
int program(int argc, char **argv);
