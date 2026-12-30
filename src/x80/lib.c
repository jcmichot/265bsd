#include "lib.h"
Xapi *os;
static char *av[42];
void puts80(const char *s){outs(s);putchar(10);}
void dec80(u32 n,u8 width){
    char digits[12];
    ultoa(n,digits,10);
    while(width>strlen(digits)){putchar(' ');width--;}
    outs(digits);
}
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
        if(ac==41){puts80("argument limit");return 2;}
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
