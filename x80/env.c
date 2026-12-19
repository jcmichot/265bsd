/* Export attributes belong to the shell, never to the command's BSS. */
#include "lib.h"
int program(int argc,char **argv){
    u8 i;
    int a,missing=0;
    char *s;
    for(a=1;a<argc || a==1;a++){
        for(i=0;i<24;i++){
            s=os->bindings+48*i;
            if(os->attributes[i]!=1||!*s)continue;
            if(argc==1)puts80(s);
            else if(!strncmp(s,argv[a],strlen(argv[a]))&&s[strlen(argv[a])]=='='){
                puts80(strchr(s,'=')+1);
                break;
            }
        }
        if(argc>1&&i==24)missing=1;
    }
    return missing;
}
