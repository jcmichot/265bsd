/* V7 echo. Compact the private arguments in place before writing. */
#include "common.h"
main()
{
    char *s,*p;
    int count,nl;
    s=ARGS;
    /* A single plain argument needs no folding or option scan. */
    if(*s!=45 && !strchr(s,32)) {
        count=strlen(s);
        s[count]=10;
        send(s,count+1);
        exit(0);
    }
    p=s;
    count=0;
    nl=1;
    while(*s) {
        while(*s==' ') s++;
        if(!*s) break;
        if(++count>40) { send("ARG LIMIT\n",10); exit(2); }
        if(count==1 && s[0]=='-' && s[1]=='n') {
            nl=0;
            while(*s && *s!=' ') s++;
        } else {
            if(p!=ARGS) *p++=' ';
            while(*s && *s!=' ') *p++=*s++;
        }
    }
    if(nl) *p++=10;
    send(ARGS,p-ARGS);
    exit(0);
}
