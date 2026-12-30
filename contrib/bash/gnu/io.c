/* File I/O is deliberately short on input. In particular, never wait
 * for a second terminal character in the same read. */
#include "abi.h"
#include "unistd.h"
#include <fcntl.h>
#include <stdarg.h>
#ifdef GNU_TTY
extern int canonical(int),line_read(byte *,unsigned);
extern int tty_input(int,int),tty_paused(int);
#endif
byte tty_cache[8];
static unsigned creation_mask=0022;
int umask(int mask){
    unsigned old=creation_mask;
    creation_mask=mask&0777;
    return old;
}
int read(int fd,void *buf,unsigned len){
    int n;
    if((unsigned)fd>=8)return failure(EBADF);
    if(!len)return 0;
#ifdef GNU_TTY
    if(canonical(fd))return line_read(buf,len);
#endif
    ARG=fd;COUNT=len>128?128:len;
    n=checked(3,EIO);
    if(n==1)*(byte *)buf=DATA[0];
    else if(n>0)memcpy(buf,DATA,n);
#ifdef GNU_TTY
    if(n==1)*(byte *)buf=tty_input(fd,*(byte *)buf);
#endif
    return n;
}
int write(int fd,const void *buf,unsigned len){
    unsigned done=0;
    int n;
    if((unsigned)fd>=8)return failure(EBADF);
#ifdef GNU_TTY
    if(tty_paused(fd))return failure(EAGAIN);
#endif
    while(len){
        ARG=fd;COUNT=len>128?128:len;
        if(len==1)DATA[0]=((const byte *)buf)[done];
        else memcpy(DATA,(const byte *)buf+done,COUNT);
        n=checked(4,EIO);
        if(n<=0)return done?(int)done:n;
        len-=n;done+=n;
    }
    return done;
}
int close(int fd){
    if((unsigned)fd>=8)return failure(EBADF);
    tty_cache[fd]=0;
    ARG=fd;
    return checked(6,EBADF);
}
int isatty(int fd){
    if((unsigned)fd>=8)return 0;
    /* Cache successful terminal probes only. A free slot stays unknown. */
    if(tty_cache[fd])return 1;
    ARG=6;COUNT=fd;
    if(brk65(91)!=1)return 0;
    tty_cache[fd]=1;
    return 1;
}

int open(const char *name,int flags,...){
    va_list ap;
    unsigned mode;
    if(bsd_path(name)<0)return -1;
    if(flags==O_RDONLY)ARG=0;
    else if((flags&(O_WRONLY|O_CREAT))==(O_WRONLY|O_CREAT)
            && !(flags&(O_APPEND|O_RDONLY)) && (flags&(O_EXCL|O_TRUNC)))
    {
        va_start(ap,flags);
        mode=va_arg(ap,int);
        va_end(ap);
        ARG=9;COUNT=!!(flags&O_EXCL);
        *(unsigned *)DATA=mode&~creation_mask;
        if(checked(91,EEXIST)<0||bsd_path(name))return -1;
        ARG=1;
    }
    else return failure(EINVAL);
    memset(tty_cache,0,sizeof(tty_cache));
    return checked(5,ENOENT);
}
int unlink(const char *name){
    if(bsd_path(name)<0)return -1;
    ARG=0;
    return brk65(62)?failure(ENOENT):0;
}
int mkfifo(const char *name,mode_t mode){
    (void)mode;
    if(bsd_path(name)<0)return -1;
    return checked(78,EEXIST);
}

char *ttyname(int fd){return isatty(fd)?"/dev/console":0;}
long lseek(int fd,long pos,int origin){
    if((unsigned)fd>=8||(unsigned)origin>2)return failure(EINVAL);
    ARG=5;COUNT=fd;
    *(long*)DATA=pos;DATA[4]=origin;
    if(checked(91,ESPIPE)<0)return -1L;
    return *(long*)DATA;
}

/* A fork copies this private directory. Never change the kernel shell's
 * current directory when a GNU child executes a cd builtin. */
char bsd_cwd[48];
static int initial_directory(void){
    if(*bsd_cwd)return 0;
    ARG=0;
    if(brk65(65)||strlen((char*)DATA)>=sizeof(bsd_cwd))return failure(ERANGE);
    strcpy(bsd_cwd,(char*)DATA);
    return 0;
}
char *getcwd(char *buf,unsigned size){
    if(initial_directory())return 0;
    if(strlen(bsd_cwd)>=size){failure(ERANGE);return 0;}
    return strcpy(buf,bsd_cwd);
}
int bsd_path(const char *name){
    unsigned len=0;
    if(!name||!*name)return failure(ENOENT);
    if(*name!='/'){
        if(initial_directory())return -1;
        strcpy(PATH,bsd_cwd);
        len=strlen(PATH);
        if(len>1)PATH[len++]='/';
    }
    if(strlen(name)>=sizeof(bsd_cwd)-len)return failure(ERANGE);
    strcpy(PATH+len,name);
    return 0;
}
