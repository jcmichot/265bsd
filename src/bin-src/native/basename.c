/* V7 basename, adapted to the 265BSD BRK argument area.
 * See contrib/v7 and LICENSE-Caldera.txt. */
#include "common.h"
main()
{
    char *s,*p,*suffix,*end;
    int n,count;
    s=ARGS;
    while(*s==' ') s++;
    if(!*s) { send("\n",1); exit(1); }
    p=s;
    count=0;
    while(*p) {
        if(++count>16) { send("ARG LIMIT\n",10); exit(2); }
        p=strchr(p,32);
        if(!p) break;
        while(*p==' ') *p++=0;
        if(count==1) suffix=p;
    }
    p=strrchr(s,'/');
    if(p) s=p+1;
    end=s+strlen(s);
    if(count>1) {
        n=strlen(suffix);
        if(n<=end-s && !strcmp(end-n,suffix)) end-=n;
    }
    *end=10;
    send(s,end-s+1);
    exit(0);
}
