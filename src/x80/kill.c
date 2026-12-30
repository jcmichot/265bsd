/* Validate every selector before handing off to PROC. The scheduler
 * cannot change the foreground snapshot during a synchronous call. */
#include "lib.h"
#include <ctype.h>
static const char *names[]={"0","HUP","INT","QUIT","ILL","TRAP","ABRT","EMT",
    "FPE","KILL","BUS","SEGV","SYS","PIPE","ALRM","TERM","URG","STOP",
    "CONT","TSTP","CHLD","TTIN","TTOU","IO","XCPU","XFSZ","VTALRM",
    "PROF","WINCH","INFO","USR1","USR2"};
static int numeric(char *s){
    int n=0;
    if(!*s)return -1;
    while(*s){
        if(!isdigit(*s))return -1;
        n=n*10+*s++-'0';
        if(n>254)return -1;
    }
    return n;
}
int program(int argc,char **argv){
    const Monitor *k=os->monitor;
    int a=1,sig=15,wanted;
    u8 i,found;
    char *s,*base;
    if(a<argc && argv[a][0]=='-'){
        s=argv[a++]+1;
        for(base=s;*base;base++)*base=toupper(*base);
        if(!strncmp(s,"SIG",3))s+=3;
        sig=numeric(s);
        if(sig<0)for(sig=1;sig<32 && strcmp(s,names[sig]);sig++);
        if(sig>31){puts80("bad signal");return 2;}
    }
    if(a==argc){puts80("usage: kill [-signal] pid ... | killall [-signal] name ...");return 2;}
    memset(signalTargets,0,TASKS);
    for(;a<argc;a++){
        found=0;
        wanted=numeric(argv[a]);
        for(i=0;i<*k->capacity;i++){
            if(!k->tasks[i].state||k->tasks[i].state==2)continue;
#ifdef BY_NAME
            base=strrchr(k->tasks[i].name,'/');
            if(strcmp(argv[a],base?base+1:k->tasks[i].name))continue;
#else
            if(*argv[a]=='-'){
                if(os->groups[i]!=numeric(argv[a]+1))continue;
            }else if(publicPid[i]!=wanted)continue;
#endif
            signalTargets[i]=sig+1;
            found=1;
        }
        if(!found){outs(argv[a]);puts80(": no such process");return 1;}
    }
    k->m->refresh=10;
    return 0;
}
