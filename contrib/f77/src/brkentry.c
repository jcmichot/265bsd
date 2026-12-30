/* Adapt the flat private argument string to the existing pass main(). */
#include <string.h>
extern int program(int argc,char **argv);
static char *argv[8];
int entry(void)
{
    char *p=(char*)0x9d00;
    int argc=1;
    argv[0]="f77pass";
    while(*p){
        while(*p==' ')++p;
        if(!*p)break;
        if(argc==7)return 2;
        argv[argc++]=p;
        while(*p&&*p!=' ')++p;
        if(*p)*p++=0;
    }
    argv[argc]=0;
    return program(argc,argv);
}
