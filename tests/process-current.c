#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/wait.h>

main()
{
    char *s,buf[8];
    int av[2],ev[2];
    int p,d,r,w,status,g;
    s=getenv("CHECK");
    if(s && !strcmp(s,"after")){
        puts80("exec environment OK");
        exit(17);
    }
    if(!s || strcmp(s,"before"))return 1;
    if(!environ)return 15;
    puts80("initial environment OK");
    if(setenv("TEST","x",1)||putenv("SECOND=y"))return 2;
    if(strcmp(getenv("TEST"),"x")||strcmp(getenv("SECOND"),"y"))return 3;
    if(unsetenv("TEST")||getenv("TEST"))return 4;
    puts80("environment edits OK");
    if(mkfifo("/tmp/q",0644))return 5;
    r=open("/tmp/q",0);
    w=open("/tmp/q",1);
    if(r<0||w<0||dup2(w,7)!=7)return 6;
    close(w);
    if(write(7,"abc",3)!=3||read(r,buf,3)!=3||memcmp(buf,"abc",3))return 7;
    close(r);close(7);unlink("/tmp/q");
    puts80("fifo and dup2 OK");
    g=getpgrp();
    printf("group %d pid %d\n",g,getpid());if(g!=getpid())return 8;
    p=fork();
    printf("fork %d\n",p);if(p<0)return 9;
    if(!p){
        if(getpgrp()!=g||setpgid(0,0)||getpgrp()!=getpid())exit(10);
        if(strcmp(getenv("CHECK"),"before"))exit(11);
        av[0]="check";av[1]=0;
        ev[0]="CHECK=after";ev[1]=0;
        puts80("before exec");execve("/check",av,ev);
        exit(12);
    }
    d=waitpid(p,&status,0);
    printf("wait %d status %d\n",d,status);if(d!=p||WEXITSTATUS(status)!=17)return 13;
    if(strcmp(getenv("CHECK"),"before"))return 14;
    puts80("process suite OK");
    return 0;
}
