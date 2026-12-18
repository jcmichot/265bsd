/* Filtres de flux. Copier le bloc avant d'écrire, car les appels BRK
 * utilisent la même fenêtre pour l'entrée et la sortie. */
#include "io.h"
#ifdef CMD_tail
static char rows[10][512];
#else
static char rows[1][512];
#endif
static char block[128];
int entry(void) {
    u8 index=0,lines=0,fd,n,i,hit=0;
    u16 len=0;
#ifdef CMD_grep
    fd=openfile(split(args),0);
#else
    fd=openfile(args,0);
#endif
    do {
        n=readbuf(fd);
        if(n)memcpy(block,BUF,n);
        else if(len)block[0]=10;
        else break;
        i=0;
        do {
            if(block[i]!=10) {
                if(len==511)error("LINE LIMIT");
                rows[index][len++]=block[i];
            } else {
                rows[index][len]=0;len=0;
#ifdef CMD_tail
                if(lines<10)lines++;
                if(++index==10)index=0;
#elif defined(CMD_head)
                puts65(rows[0]);
                if(++lines==10){flush();return 0;}
#else
                if(strstr(rows[0],args)){puts65(rows[0]);hit=1;}
#endif
            }
        }while(++i<n);
    }while(n);
#ifdef CMD_tail
    if(lines<10)index=0;
    while(lines--){
        puts65(rows[index]);
        if(++index==10)index=0;
    }
#endif
    flush();
#ifdef CMD_grep
    return !hit;
#else
    return 0;
#endif
}
