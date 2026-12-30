/* Translate process IDs, status words and descriptor pairs to the MP1 ABI. */
#include "abi.h"
#include "unistd.h"
#include "signal.h"
int getpid(void){return brk65(20);}
int getppid(void){return brk65(66);}
int getpgrp(void){return brk65(76);}
int fork(void){return checked(2,EAGAIN);}
int execve(const char *file,char **argv,char **env){
    PARAM(0)=(void *)file;
    PARAM(1)=argv;
    PARAM(2)=env;
    return checked(75,ENOEXEC);
}
int setpgid(int pid,int group){
    if((unsigned)pid>254||(unsigned)group>254)return failure(EINVAL);
    ARG=pid;COUNT=group;
    return checked(77,ESRCH);
}
int killpg(int group,int sig){
    if((unsigned)group>254||(unsigned)sig>31)return failure(EINVAL);
    ARG=group;COUNT=sig;
    return checked(79,ESRCH);
}
int kill(int pid,int sig){
    if(pid==0||pid < -1)return killpg(-pid,sig);
    if(pid<1||pid>254||(unsigned)sig>31)return failure(EINVAL);
    ARG=pid;COUNT=sig;
    return checked(37,ESRCH);
}
int waitpid(int pid,int *status,int flags){
    int result;
    if(pid < -1 || pid>254 || (flags&~3))return failure(EINVAL);
    ARG=pid<0?0:pid;COUNT=flags;
    result=checked(63,ECHILD);
    if(result>0&&status)*status=((unsigned)ARG<<8)|((flags&2)?COUNT:0);
    return result;
}
int wait(int *status){return waitpid(-1,status,0);}
unsigned alarm(unsigned sec){
    if(sec>255){failure(EINVAL);return 0;}
    ARG=sec;
    return brk65(27);
}
int pipe(int *fds){
    int reader;
    memset(tty_cache,0,sizeof(tty_cache));
    reader=checked(42,EMFILE);
    if(reader<0)return -1;
    fds[0]=reader;fds[1]=ARG;
    return 0;
}
int dup(int fd){
    if((unsigned)fd>=8)return failure(EBADF);
    ARG=fd;
    memset(tty_cache,0,sizeof(tty_cache));
    return checked(41,EBADF);
}
int dup2(int fd,int to){
    if((unsigned)fd>=8||(unsigned)to>=8)return failure(EBADF);
    tty_cache[to]=0;
    ARG=fd;COUNT=to;
    return checked(90,EBADF);
}
