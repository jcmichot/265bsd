#include "lib.h"
Xapi *os;
#ifdef LONG_ARGS
/* Bulk writes are limited to one BRK-sized record. Do not buffer tty or
 * pipe output. An append starts at the size after shell redirection. */
static char bytes[128];
static u8 pending, io_error;
static u32 position;

static void drain(void)
{
    if (!pending || io_error) return;
    if (vol->write(*os->destination, position, bytes, pending) != pending)
        io_error = 1;
    else position += pending;
    pending = 0;
}

void arg_put(u8 c)
{
    if (!*os->destination) { os->put(c); return; }
    if (io_error) return;
    bytes[pending++] = c;
    if (pending == sizeof(bytes)) drain();
}

void arg_print(const char *s)
{
    if (!*os->destination) { os->print(s); return; }
    while (*s) arg_put(*s++);
}
#else
#ifdef FORWARD_ARGS
static char *av[81];
#else
static char *av[42];
#endif
#endif
void puts80(const char *s){outs(s);putchar(10);}
void dec80(u32 n,u8 width){
    char digits[12];
    ultoa(n,digits,10);
    while(width>strlen(digits)){putchar(' ');width--;}
    outs(digits);
}
#ifdef LONG_ARGS
#define X80_ARGS
#include "../bin-src/longargs.h"
u8 entry(Xapi *interface) {
    u8 result;
    os = interface;
    pending = io_error = 0;
    if (*os->destination) position = vol->size(*os->destination);
#ifdef FLAT_ARGS
    /* Preserve spacing in raw input unless the shell marked a pattern. */
    {
        char *scan = os->arguments;
        while (*scan && !((u8)*scan & 128)) ++scan;
        if (*scan) {
            if (!unpack(0, os->arguments)) {
                puts80("argument list too long");
                drain();
                return 2;
            }
            os->arguments = (char *)words;
        }
        result = program(0, 0);
    }
#else
    if (!unpack(os->command, os->arguments)) {
        puts80("argument list too long");
        drain();
        return 2;
    }
    result = program(arg_count, words);
#endif
    drain();
    return io_error ? 1 : result;
}
#else
u8 entry(Xapi *interface) {
    int ac=1;
    char *s;
    os=interface;
    av[0]=os->command;
    s=os->arguments;
#ifndef RAW_ARGS
    while(*s){
        while(*s==' ')s++;
        if(!*s)break;
        if(ac==sizeof(av)/sizeof(av[0])-1){puts80("argument limit");return 2;}
        av[ac++]=s;
        while(*s&&*s!=' ')s++;
        if(*s)*s++=0;
    }
#else
    if(*s)av[ac++]=s; /* Conserver espaces et texte après le nom. */
#endif
    av[ac]=0;
    return program(ac,av);
}
#endif
