#include "io.h"
#include "mp.h"

/* Identical virtual addresses, distinct instructions and private state. */
static u8 counter;
#pragma code-name ("MP0")
static u8 first(void){
    counter++;
    mpyield();
    return counter+10;
}
#pragma code-name ("MP1")
static u8 second(void){
    counter+=3;
    mpyield();
    return counter+20;
}
#pragma code-name ("MP2")
static u8 third(void){
    mpyield();
    return 17;
}
#pragma code-name ("CODE")
static char *av[]={"mpcheck","after",0};
static char *ev[]={"TEST=private",0};
int entry(void){
    u8 child;
    if(!strcmp(args,"reject")){
        if(mpmap(0)||first()!=11)return 2;
        *(char**)0x9f10="/badmp";
        *(char***)0x9f12=av;
        *(char***)0x9f14=ev;
        if(mpexec()!=255 || first()!=12 || strcmp(args,"reject") ||
           !strcmp((char*)0x9b00,"TEST=private"))
            error("exec failure damaged image");
        puts65("MP1 invalid exec preserved");
        flush();
        return 0;
    }
    if(!strcmp(args,"after")){
        if(strcmp((char*)0x9b00,"TEST=private")||mpmap(2))return 9;
        return third();
    }
    if(mpmap(0)||first()!=11||mpmap(3)!=255||first()!=12)
        error("bank validation failed");
    child=mpfork();
    if(child==255)error("fork failed");
    if(!child){
        if(mpmap(1)||second()!=25)return 4;
        *(char**)0x9f10="/usr/local/bin/mpcheck";
        *(char***)0x9f12=av;
        *(char***)0x9f14=ev;
        mpexec();
        return 5;
    }
    if(first()!=13)error("parent mapping lost");
    if(mpwait()!=child||FD!=17)error("exec or wait failed");
    if(counter!=3||first()!=14)error("parent state lost");
    puts65("MP1 fork execve wait OK");
    flush();
    return 0;
}
