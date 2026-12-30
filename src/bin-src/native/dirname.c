#include "common.h"
/* Match the original command's treatment of trailing slashes. */
main()
{
    char *s,*p;
    s=ARGS;
    p=strchr(s,32);
    if(!p) p=s+strlen(s);
    while(p>s+1 && p[-1]=='/') p--;
    *p=0;
    p=strrchr(s,'/');
    if(!p) { *s='.'; p=s+1; }
    else if(p==s) p++;
    *p=10;
    send(s,p-s+1);
    exit(0);
}
