/* A test-only TAP double: all frames stay on a private socket pair. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <linux/if_tun.h>
#include <linux/if.h>
#include <stdarg.h>
#include <unistd.h>
#include <stdlib.h>
static int endpoint=-1;
static int file(const char *sym,const char *path,int flags,va_list args){
    int (*real)(const char*,int,...)=dlsym(RTLD_NEXT,sym);
    if (!strcmp(path,"/dev/net/tun")) {
        endpoint=dup(atoi(getenv("TEST_FD")));
        fcntl(endpoint,F_SETFL,O_NONBLOCK);
        fprintf(stderr,"private TAP test endpoint %d\n",endpoint);
        return endpoint;
    }
    return flags&O_CREAT?real(path,flags,va_arg(args,int)):real(path,flags);
}
#define WRAP(fn) int fn(const char*p,int f,...){va_list a;va_start(a,f);int rc=file(#fn,p,f,a);va_end(a);return rc;}
WRAP(open)
WRAP(open64)
int ioctl(int fd,unsigned long op,...){
    va_list a;va_start(a,op);void *arg=va_arg(a,void*);va_end(a);
    if(fd>=0 && fd==endpoint && op==TUNSETIFF){
        strcpy(((struct ifreq*)arg)->ifr_name,"mock65");return 0;
    }
    int (*real)(int,unsigned long,...)=dlsym(RTLD_NEXT,"ioctl");
    return real(fd,op,arg);
}
