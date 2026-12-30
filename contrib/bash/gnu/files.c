#include "abi.h"
#include "unistd.h"
#include "sys/stat.h"
#include "dirent.h"
#include <stdlib.h>
#include <stdarg.h>

static int metadata(byte function,byte fd,struct stat *st){
    ARG=function;COUNT=fd;
    if(checked(91,function?EBADF:ENOENT)<0)return -1;
    memcpy(st,DATA,sizeof(*st));
    return 0;
}
int stat(const char *name,struct stat *st){
    if(bsd_path(name)<0)return -1;
    return metadata(0,0,st);
}
int fstat(int fd,struct stat *st){
    if((unsigned)fd>=8)return failure(EBADF);
    return metadata(1,fd,st);
}
int access(const char *name,int mask){
    struct stat s;
    if(stat(name,&s))return -1;
    if((mask&X_OK)&&!(s.st_mode&0111))return failure(EACCES);
    if((mask&R_OK)&&!(s.st_mode&0444))return failure(EACCES);
    if((mask&W_OK)&&!(s.st_mode&0222))return failure(EACCES);
    return 0;
}
int fcntl(int fd,int cmd,...){
    va_list ap;
    int arg;
    if((unsigned)fd>=8)return failure(EBADF);
    COUNT=fd;
    if(cmd==0){
        va_start(ap,cmd);
        arg=va_arg(ap,int);
        va_end(ap);
        if((unsigned)arg>=8)return failure(EINVAL);
        ARG=3;DATA[0]=arg;
        memset(tty_cache,0,sizeof(tty_cache));
        return checked(91,EMFILE);
    }
    ARG=4;
    arg=checked(91,EBADF);
    if(arg<0)return -1;
    if(cmd==3)return arg;
    if(cmd==1)return 0;
    return failure(ENOSYS);
}

int chdir(const char *name){
    struct stat s;
    char *start,*p,*last;
    /* Check existence before normalizing, including missing/.. */
    if(stat(name,&s))return -1;
    if((s.st_mode&S_IFMT)!=S_IFDIR)return failure(ENOTDIR);
    if(bsd_path(name))return -1;
    p=PATH;
    strcpy(bsd_cwd,"/");
    while(*p){
        while(*p=='/')p++;
        if(!*p)break;
        start=p;
        while(*p&&*p!='/')p++;
        if(*p)*p++=0;
        if(!strcmp(start,"."))continue;
        if(!strcmp(start,"..")){
            last=strrchr(bsd_cwd,'/');
            last[last==bsd_cwd]=0;
        }else{
            if(bsd_cwd[1])strcat(bsd_cwd,"/");
            strcat(bsd_cwd,start);
        }
    }
    return 0;
}
