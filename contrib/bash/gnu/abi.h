#ifndef BSD_ABI
#define BSD_ABI
#include <errno.h>
#include <string.h>
typedef unsigned char byte;
extern byte __fastcall__ brk65(byte);
#ifdef GNU_DELIVERY
extern byte __fastcall__ bsd_call(byte);
#define brk65 bsd_call
#endif
#define ARG (*(volatile byte*)0x9f04)
#define COUNT (*(volatile byte*)0x9f05)
#define PARAM(i) (((void * volatile *)0x9f10)[i])
#define DATA ((byte*)0x9f80)
#define PATH ((char*)0x9f10)
/* The descriptor map belongs to this process, including after fork. */
extern byte tty_cache[8];
int bsd_path(const char *);
extern char bsd_cwd[48];
#define ECHILD 40
#define ESRCH 41
#define EPERM 42
#ifndef ENOTDIR
#define ENOTDIR 43
#endif
static int failure(int error){
    errno=error;
    return -1;
}
static int checked(byte operation,int error){
    byte result=brk65(operation);
    if(result==255)return failure(error);
    return result;
}
#endif
