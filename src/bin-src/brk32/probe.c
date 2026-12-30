#include "io.h"
#include "mp.h"
#ifdef BRK32
#include "brk32.h"
#endif
static volatile unsigned count;
extern void __fastcall__ mark(u8 id);
#ifdef BRK32
#define allocSmall malloc
#define freeSmall free
#else
extern char * __fastcall__ allocSmall(unsigned size);
extern void __fastcall__ freeSmall(char *p);
#endif
#if OVTEST
#pragma code-name ("OV0")
static unsigned first(void){return ++count;}
#pragma code-name ("OV1")
static unsigned second(void){return count+=2;}
#pragma code-name ("CODE")
#endif
int entry(void){
    static char *av[]={"mpcheck","after",0};
    static char *ev[]={"TEST=private",0};
    unsigned char child;
    volatile unsigned i;
    char *p;
#ifdef BRK32
    if(!strcmp(args,"after")){
        if(strcmp((char*)0x9b00,"TEST=private"))return 21;
        return 17;
    }
#endif
    mark(1);
    puts65("BEGIN");flush();
    mark(2);
    for(i=0;i<16;i++){
        p=allocSmall(128);
        if(!p)error("small heap");
        p[127]=17;
        freeSmall(p);
    }
    mark(3);
#ifdef BRK32
    p=sbrk(0);
    if(sbrk(128)!=p || sbrk(0)!=p+128 || brk(p))error("break");
    p=calloc(64,2);
    if(!p || p[127] || p[0])error("calloc");
    p[63]=19;
    p=realloc(p,512);
    if(!p || p[63]!=19 || realloc(p,32768u))error("realloc");
    free(p);
    p=malloc(24576);
    if(!p || malloc(8192))error("allocation failed");
    p[24575]=37;
    puts65("HEAP OK");flush();
#else
    p=output+95;
#endif
    mark(4);
    for(i=0;i<20000;i++)count++;
    mark(5);
    if(count!=20000)error("IRQ state");
    puts65("LOOP OK");flush();
#if OVTEST
    count=0;
    mark(14);
    if(overlay(0)||first()!=1||overlay(1)||second()!=3||overlay(2)!=-1||second()!=5)
        error("overlay error");
    mark(15);
    puts65("OVERLAY OK");flush();
#endif
    mark(6);
    for(i=0;i<20;i++)mpyield();
    mark(7);
    puts65("YIELD OK");flush();
    *p=17;
    mark(8);
#ifdef BRK32
    child=fork();
#else
    child=mpfork();
#endif
    mark(child?9:10);
    if(child==255)error("fork failed");
    /* No voluntary yields here. A real IRQ must interrupt both loops. */
    count=0;
    for(i=0;i<18000;i++)count++;
    mark(child?11:12);
    if(count!=18000)error("preemption");
    if(!child){
        *p=35;
#ifdef BRK32
        if(p[24575]!=37)return 19;
        p[24575]=42;
#endif
#ifdef BRK32
        if(execve("/missing",av,ev)!=-1 || *p!=35)return 20;
#if OVTEST
        execve("/usr/local/bin/br32",av,ev);
#else
        execve("/usr/local/bin/mpcheck",av,ev);
#endif
#else
        *(char**)0x9f10="/missing";
        *(char***)0x9f12=av;
        *(char***)0x9f14=ev;
        if(mpexec()!=255 || *p!=35)return 20;
        *(char**)0x9f10="/usr/local/bin/mpcheck";
        *(char***)0x9f12=av;
        *(char***)0x9f14=ev;
        mpexec();
#endif
        return 5;
    }
    {
        u8 w=mpwait();
        if(w!=child)error("wait");
    }
    mark(13);
    if(FD!=17){number(FD);error(" exec status");}
    if(*p!=17)error("alias");
#ifdef BRK32
    if(p[24575]!=37)error("heap alias");
    free(p);
#endif
    puts65("FORK EXEC OK");flush();
    return 0;
}
