#include "unistd.h"
#include "sys/stat.h"
#include "mp.h"
#include <fcntl.h>
#include <string.h>
static int check(void){
    struct stat s;
    int fd,copy;
    char c;
    if(!isatty(1))return 5;
    if(stat("/bin/bash",&s))return 6;
    if(s.st_size<1024)return 1;
    fd=open("/etc/hostname",O_RDONLY);
    if(fd<0||isatty(fd)||fstat(fd,&s)||s.st_size<3)return 2;
    copy=fcntl(fd,0,4);
    if(copy<4||lseek(copy,1L,0)!=1||read(fd,&c,1)!=1||c!='6')return 3;
    close(copy);close(fd);
    if(access("/bin/sh",X_OK)||access("/missing",F_OK)==0)return 4;
    if(chdir("/bin")||access("sh",X_OK)||chdir("../etc")||access("hostname",R_OK))return 7;
    if(!chdir("/missing")||access("hostname",R_OK))return 8;
    write(1,"GNU V7 OK\n",10);
    return 0;
}
int entry(void){
    int rc=check();
    char msg[]="failed 0\n";
    if(rc){msg[7]+=rc;write(1,msg,9);}
    return rc;
}
