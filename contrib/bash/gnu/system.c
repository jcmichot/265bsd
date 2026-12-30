/* System identity for the single-user 265BSD kernel. */
#include "abi.h"
#include "unistd.h"
#include "pwd.h"
#include <time.h>
#include <fcntl.h>

static struct passwd root = {"root","*",0,0,"System administrator","/","/bin/sh"};
static byte enumerated;

int getuid(void){return 0;}
int geteuid(void){return 0;}
int getgid(void){return 0;}
int getegid(void){return 0;}
int setuid(uid_t id){return id ? failure(EPERM) : 0;}
int setgid(gid_t id){return id ? failure(EPERM) : 0;}
struct passwd *getpwnam(const char *s){return strcmp(s,"root") ? 0 : &root;}
struct passwd *getpwuid(uid_t id){return id ? 0 : &root;}
struct passwd *getpwent(void){
    if(enumerated)return 0;
    enumerated=1;
    return &root;
}
void setpwent(void){enumerated=0;}
void endpwent(void){enumerated=0;}

int gethostname(char *name,unsigned len){
    int fd,n;
    unsigned used=0;
    char c;
    fd=open("/etc/hostname",O_RDONLY);
    if(fd<0)return -1;
    while((n=read(fd,&c,1))==1 && c!='\n' && c!='\r'){
        if(used==len)break;
        name[used++]=c;
    }
    close(fd);
    if(n<0)return failure(EIO);
    if(used==len)return failure(ERANGE);
    name[used]=0;
    return 0;
}

int __fastcall__ clock_gettime(clockid_t id,struct timespec *tp){
    if(id!=CLOCK_REALTIME)return failure(EINVAL);
    if(checked(116,EIO)<0)return -1;
    tp->tv_sec=*(unsigned long *)DATA;
    tp->tv_nsec=*(long *)(DATA+4)*1000L;
    return 0;
}

void bcopy(const void *src,void *dst,unsigned len){
    memmove(dst,src,len);
}

/* Use the process-private MP1 vector, including after execve. */
char *__fastcall__ getenv(const char *name){
    char **env=(char **)0x9da8;
    unsigned len=strlen(name);
    if(!len || strchr(name,'='))return 0;
    while(*env){
        if(!strncmp(*env,name,len)&&(*env)[len]=='=')return *env+len+1;
        env++;
    }
    return 0;
}
