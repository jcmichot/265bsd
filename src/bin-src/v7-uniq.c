/* V7 uniq with streaming input and optional field and character skips. */
#define PROGRAM_NAME "uniq"
#include "v7stream.h"
static char lines[2][640];
static unsigned fields,letters;
static char mode;
static char *skip(char *s){
    unsigned nf=fields,nl=letters;
    while(nf--){
        while(*s==' '||*s==9)s++;
        while(*s&&*s!=' '&&*s!=9)s++;
    }
    while(nl--&&*s)s++;
    return s;
}
static void pline(char *s,u32 n){
    if((mode=='u'&&n>1)||(mode=='d'&&n==1))return;
    if(mode=='c'){number(n);emit(' ');}
    puts65(s);
}
static int program(int ac,char **av){
    u8 i=0;
    u32 count=1;
    while(ac>1){
        char *p=av[1];
        if(*p=='+'&&p[1])letters=atoi(p+1);
        else if(*p=='-'&&p[1]){
            if(p[1]>='0'&&p[1]<='9')fields=atoi(p+1);
            else if(strchr("udc",p[1])&&!p[2])mode=p[1];
            else error("usage: uniq [-duc] [-fields] [+chars] [file]");
        }else break;
        ac--;av++;
    }
    if(ac>2)error("uniq: use > for output");
    attach(&left,ac==2?av[1]:"-");
    if(!readline7(&left,lines[0],640))return 0;
    while(readline7(&left,lines[i^1],640)){
        if(!strcmp(skip(lines[i]),skip(lines[i^1])))count++;
        else{pline(lines[i],count);count=1;i^=1;}
    }
    pline(lines[i],count);return 0;
}
