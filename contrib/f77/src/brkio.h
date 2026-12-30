#ifndef F77_BRKIO_H
#define F77_BRKIO_H
/* BSD 0.27.8 BRK32 private mailbox. Each syscall transfers <=128 bytes.
 * No x80 filesystem pointers, no cc65 host stdio backend. */
#include <string.h>
#define B32_ARG (*(volatile unsigned char*)0x9f04)
#define B32_COUNT (*(volatile unsigned char*)0x9f05)
#define B32_PATH ((char*)0x9f10)
#define B32_DATA ((unsigned char*)0x9f80)
extern unsigned char openfd(void),getfd(void),putfd(void),seekfd(void),pathop(void);
extern void closefd(void);

static unsigned char b32open(const char *path,unsigned char mode)
{
    if(!*path||strlen(path)>47)return 255;
    strcpy(B32_PATH,path);B32_ARG=mode;
    return openfd();
}
static void b32close(unsigned char fd){B32_ARG=fd;closefd();}
static int b32seek(unsigned char fd,unsigned long offset)
{
    B32_ARG=fd;*(unsigned long*)B32_DATA=offset;
    return seekfd()==0;
}
static int b32read(unsigned char fd,unsigned char *p,unsigned n)
{
    unsigned char chunk,got;
    while(n){
        chunk=n>128?128:(unsigned char)n;
        B32_ARG=fd;B32_COUNT=chunk;got=getfd();
        if(!got||got>chunk)return 0;
        memcpy(p,B32_DATA,got);p+=got;n-=got;
    }
    return 1;
}
/* Short read for a regular sequential stream. EOF is 0, errors -1.
 * BRK32 transfers are at most 128 bytes even for a larger pass buffer. */
#ifdef F77_BRKSTREAM
static int b32read_some(unsigned char fd,unsigned char *p,unsigned n)
{
    unsigned char chunk,got;
    unsigned done=0;
    while(n){
        chunk=n>128?128:(unsigned char)n;
        B32_ARG=fd;B32_COUNT=chunk;got=getfd();
        if(got>chunk)return -1;
        if(!got)break;
        memcpy(p+done,B32_DATA,got);done+=got;n-=got;
    }
    return done;
}
#endif
static int b32write(unsigned char fd,const unsigned char *p,unsigned n)
{
    unsigned char chunk,written;
    while(n){
        chunk=n>128?128:(unsigned char)n;
        memcpy(B32_DATA,p,chunk);
        B32_ARG=fd;B32_COUNT=chunk;written=putfd();
        if(!written||written>chunk)return 0;
        p+=written;n-=written;
    }
    return 1;
}
static void b32unlink(const char *path)
{
    strcpy(B32_PATH,path);B32_ARG=0;pathop();
}
static void b32message(const char *s)
{
    b32write(1,(const unsigned char*)s,strlen(s));
    b32write(1,(const unsigned char*)"\n",1);
}
#endif
