/* Foreground console adapter shared by the cross-built V7 games. */
#include "../lib.h"
#include <stdarg.h>
#include <setjmp.h>
static jmp_buf quitGame;
static void quit(void){
    putchar(10);
    longjmp(quitGame,1);
}
static u8 gameKey(void){
    u8 c;
    os->refresh();
    c=os->getkey();
    if(c==3||c==4||c==27)quit();
    return c==13?10:c;
}
static void answer(char *s,u16 cap){
    u16 n=0;
    u8 c;
    while((c=gameKey())!=10){
        if(c==8||c==127){
            if(n){n--;putchar(8);}
        }else if(c>=32&&n+1<cap){s[n++]=c;putchar(c);}
    }
    s[n]=0;
    putchar(10);
}
/* Only the conversions used by these games. Never use player text
 * as a format string. */
static void say(const char *fmt,...){
    va_list ap;
    char num[8];
    u8 width;
    va_start(ap,fmt);
    while(*fmt){
        if(*fmt!='%'){putchar(*fmt++);continue;}
        fmt++;width=0;
        while(*fmt>='0'&&*fmt<='9')width=width*10+*fmt++-'0';
        switch(*fmt++){
        case 'd':
            itoa(va_arg(ap,int),num,10);
            while(width>strlen(num)){putchar(' ');width--;}
            outs(num);break;
        case 's':outs(va_arg(ap,char*));break;
        case 'c':putchar(va_arg(ap,int));break;
        default:putchar('%');
        }
    }
    va_end(ap);
}
static void gameMain(int argc,char **argv);
int program(int argc,char **argv){
    if(setjmp(quitGame))return 0;
    srand(*os->irq+os->monitor->m->launches+os->monitor->m->x80*139u+*os->runs);
    gameMain(argc,argv);
    return 0;
}
