#include "io.h"
#include "mp.h"
static char *av[]={"target","after",0};
extern u8 probe_pid(void);
static char check[]="PID=AA";
static char *ev[]={"TEST=private",check,0};
int entry(void){
    u8 before=probe_pid();
    check[4]+=before>>4;
    check[5]+=before&15;
    *(char**)0x9f10=args;
    *(char***)0x9f12=av;
    *(char***)0x9f14=ev;
    if(mpexec()!=255 || probe_pid()!=before || !strcmp((char*)0x9b00,"TEST=private"))return 3;
    puts65("EXEC REJECTED");
    flush();
    return 1;
}
