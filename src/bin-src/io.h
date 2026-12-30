/* Interface BRK du processus. Chaque transfert utilise au plus 128 octets.
 * $9d00 contient une copie privée des arguments après le nom du programme. */
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8;
typedef unsigned int u16;
typedef unsigned long u32;
#define args ((char*)0x9d00)
#define FD (*(volatile u8*)0x9f04)
#define COUNT (*(volatile u8*)0x9f05)
#define PATH ((char*)0x9f10)
#define BUF ((char*)0x9f80)
extern u8 getfd(void),putfd(void),openfd(void),touchfd(void);
extern void __fastcall__ leave(u8 code);
static u8 used;
static char output[128];
static void flush(void) {
    u8 n,i=0;
    while(i<used) {
        FD=1;COUNT=used-i;
        memcpy(BUF,output+i,used-i);
        n=putfd();
        if(!n||n>used-i)leave(1);
        i+=n;
    }
    used=0;
}
static void emit(char c) {
    output[used++]=c;
    if(used==sizeof(output))flush();
}
static void text(const char *s) {while(*s)emit(*s++);}
static void puts65(const char *s) {text(s);emit(10);}
static void error(const char *s) {puts65(s);flush();leave(2);}
static void number(u32 n) {char str[12];ultoa(n,str,10);text(str);}
static u8 openfile(char *file,u8 writing) {
    u8 fd;
    if(!*file&&!writing)return 0;
    if(!*file||strlen(file)>47)error("BAD NAME");
    strcpy(PATH,file);FD=writing;fd=openfd();
    if(fd==255)error(writing?"WRITE ERROR":"NO FILE");
    return fd;
}
static u8 readbuf(u8 fd) {
    u8 n;
    FD=fd;COUNT=128;n=getfd();
    if(n>128)error("READ ERROR");
    return n;
}
static char *split(char *s) {
    while(*s&&*s!=' ')s++;
    while(*s==' ')*s++=0;
    return s;
}

#ifdef FLAT_ARGS
#include "longargs.h"
static int flat_program(void);
int entry(void)
{
    char *scan = args;
    while (*scan && !((u8)*scan & 128)) ++scan;
    if (!*scan) { words = (char **)args; return flat_program(); }
    if (!unpack(0, args)) error("argument list too long");
    return flat_program();
}
#undef args
#define args ((char *)words)
#define entry flat_program
#endif
