/* Exercise GNU-facing system interfaces on the target, including an
 * inherited pipe, a new process group and a bank change in the child. */
#include "unistd.h"
#include "mp.h"
#include <string.h>
#include <fcntl.h>
#include "sys/wait.h"
#include "signal.h"
#pragma code-name ("MP1")
static int child(int *fd){
    if(close(fd[0])||setpgid(0,0)||getpgrp()!=getpid())return 2;
    if(kill(getpid(),SIGSTOP))return 4;
    if(dup2(fd[1],1)!=1||write(1,"child",5)!=5)return 3;
    return 17;
}
#pragma code-name ("MP0")
static int test(void){
    int fd[2],p,s;
    char data[10];
    if(pipe(fd))return 1;
    p=fork();
    if(!p){
        /* Return to the resident caller before changing banks. */
        return fd[0]|(fd[1]<<8);
    }
    if(p<0||waitpid(p,&s,WUNTRACED)!=p||s!=((SIGSTOP<<8)|127))return 6;
    if(waitpid(p,&s,WUNTRACED|WNOHANG)!=0||kill(p,SIGCONT))return 7;
    if(p<0||close(fd[1])||read(fd[0],data,5)!=5||memcmp(data,"child",5))return 2;
    if(close(fd[0])||waitpid(p,&s,0)!=p||WEXITSTATUS(s)!=17)return 3;
    p=open("/tmp/b205",O_WRONLY|O_CREAT|O_TRUNC,0666);
    if(p<0||write(p,"hello",5)!=5||close(p))return 4;
    p=open("/tmp/b205",O_RDONLY);
    if(p<0||read(p,data,5)!=5||memcmp(data,"hello",5)||close(p))return 5;
    return unlink("/tmp/b205");
}
#pragma code-name ("CODE")
int entry(void){
    int fd[2],result;
    if(mpmap(0))return 126;
    result=test();
    if(result>255){
        fd[0]=result&255;fd[1]=result>>8;
        if(mpmap(1))return 126;
        return child(fd);
    }
    if(result){write(1,"ABI failed\n",11);return result;}
    write(1,"GNU ABI OK\n",11);
    return 0;
}
