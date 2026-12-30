/* Exercise MP1 command and environment import with the actual startup. */
#include "unistd.h"
#include "pwd.h"
#include <string.h>
#include "mp.h"
#pragma code-name ("MP0")
static int verify(int argc,char **argv,char **env){
    char host[48];
    if(argc!=3||strcmp(argv[1],"one")||strcmp(argv[2],"two")||argv[3])return 1;
    if(!env||!env[0]||!strchr(env[0],'='))return 2;
    if(gethostname(host,sizeof(host))||strcmp(host,"265bsd.domain.tld"))return 3;
    if(!getpwnam("root")||getpwnam("nobody")||setuid(1)!=-1)return 4;
    write(1,"MP1 startup OK\n",15);
    return 0;
}
#pragma code-name ("CODE")
int __cdecl__ gnu_main(int argc,char **argv,char **env){
    if(mpmap(0))return 126;
    return verify(argc,argv,env);
}
