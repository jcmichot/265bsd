#include "abi.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <fcntl.h>
#include <time.h>
extern signed char curx,cury;
extern int mp_word(unsigned);
extern int open(const char *,int,...);
extern int pline(const char *,...);
extern int readchar(void);
extern int docrt(void);
int CO=80,LI=24;
char *CD=0;
static char message[160];
/* Messages are immutable little-endian pairs in the auxiliary page pool. */
char *hmsg(unsigned pos){
    unsigned i,v;
    for(i=0;i<sizeof(message)-2;i+=2){
        v=mp_word(pos++);
        message[i]=v;
        message[i+1]=v>>8;
        if(!message[i]||!message[i+1])break;
    }
    message[sizeof(message)-1]=0;
    return message;
}
long *alloc(unsigned n){
    long *p=calloc(1,n);
    if(!p){puts("Hack: heap exhausted");exit(1);}
    return p;
}
int hcreat(const char *n,int mode){return open(n,O_WRONLY|O_CREAT|O_TRUNC,mode);}
int curs(int x,int y){
    ARG=1;DATA[0]=y-1;DATA[1]=x-1;
    curx=x;cury=y;
    return brk65(54);
}
int home(void){return curs(1,1);}
/* Use consoleCall(CLEAR) once instead of writing 24 blank rows. */
int clear_screen(void){
    ARG=6;
    if(brk65(65))return -1;
    curx=cury=1;
    return 0;
}
int cl_end(void){
    int i,x=curx,y=cury;
    i=(y==24?80:81)-x;
    if(i>0 && i<=80){memset(DATA,32,i);ARG=1;COUNT=i;brk65(4);}
    return curs(x,y);
}
int cl_eos(void){int y=cury;while(y<=24){curs(1,y++);cl_end();}return 0;}
int bell(void){return putchar(7);}
int backsp(void){return curs(curx-1,cury);}
int delay_output(void){return 0;}
int standoutbeg(void){return 0;}
int standoutend(void){return 0;}
int startup(void){clear_screen();puts("Hack 1.0.3");return 0;}
int setftty(void){return 0;}
int settty(char *s){clear_screen();if(s)puts(s);return 0;}
int end_of_input(void){exit(0);return 0;}
int error(const char *s,...){puts(s);exit(1);return 0;}
int panic(const char *s,...){puts(s);exit(1);return 0;}
int impossible(const char *s,...){puts(s);return 0;}
/* Use UTC from the kernel for the original moon and night rules. */
static struct tm *now(void){
    time_t t=time(NULL);
    return gmtime(&t);
}
int getyear(void){return now()->tm_year+1900;}
int setrandom(void){srand((unsigned)time(NULL));return 0;}
int night(void){int h=now()->tm_hour;return h<6||h>21;}
int midnight(void){return now()->tm_hour==0;}
int phase_of_the_moon(void){
    struct tm *t=now();
    int golden=t->tm_year%19+1, epact=(11*golden+18)%30;
    if((epact==25&&golden>11)||epact==24)epact++;
    return ((((t->tm_yday+epact)*6+11)%177)/22)&7;
}
int regularize(char *s){
    for(;*s;s++)if(*s=='.'||*s=='/')*s='_';
    return 0;
}
int uptodate(int fd){return fd>=0;}

/* Batch text reads across the MP1 gate. */
extern int read(int,void *,unsigned),close(int);
static char block[128],line[128];
static int used,avail;
static int nextline(int fd){
    int i=0;
    char c;
    while(i<127){
        if(used==avail){
            avail=read(fd,block,sizeof block);
            used=0;
            if(avail<=0)break;
        }
        c=block[used++];
        if(c=='\n')break;
        line[i++]=c;
    }
    line[i]=0;
    return i||avail>0;
}
int dohelp(void){
    int fd,n=0,c;
    pline("Long help? [yn]");
    c=readchar();
    fd=open(c=='y'?"help":"hh",0);
    if(fd<0)return pline("Cannot open help");
    used=avail=0;
    clear_screen();
    while(nextline(fd)){
        puts(line);
        if(++n==20){
            printf("--More--");
            c=readchar();
            if(c=='q'||c==27)break;
            clear_screen();
            n=0;
        }
    }
    if(n<20 && c!=113 && c!=27){printf("--More--");readchar();}
    close(fd);
    docrt();
    return 0;
}
int dowhatis(void){
    int fd,c;
    pline("Specify what?");
    c=readchar();
    fd=open("data",0);
    if(fd<0)return pline("Cannot open data");
    used=avail=0;
    while(nextline(fd)){
        if(line[0]==c && line[1]=='\t'){
            close(fd);
            return pline("%s",line+2);
        }
    }
    close(fd);
    return pline("Unknown symbol.");
}
