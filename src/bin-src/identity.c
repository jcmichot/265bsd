/* Both commands read the same persistent name, even after a manual edit. */
#include "io.h"
#define HOSTFILE "/etc/hostname"
#define SYSTEM "2.65BSD"
#define RELEASE "0.27.39"
#define MACHINE "65C02"
#define VERSION SYSTEM " " RELEASE " APPLE2E"

static char host[64];

/* Accept DNS-style labels, without a trailing dot. */
static u8 valid(const char *p){
    u8 first=1;
    if(strlen(p)>63)return 0;
    for(;*p;p++){
        char c=*p;
        if(c=='.'){
            if(first||p[-1]=='-')return 0;
            first=1;
            continue;
        }
        if(!(c>='a'&&c<='z')&&!(c>='A'&&c<='Z')&&
           !(c>='0'&&c<='9')&&(first||c!='-'))return 0;
        first=0;
    }
    return !first&&p[-1]!='-';
}
static char *hostname(void){
    u8 fd,n,i;
    strcpy(PATH,HOSTFILE);
    FD=0;
    fd=openfd();
    if(fd==255)return "265bsd.domain.tld";
    n=readbuf(fd);
    for(i=0;i<n&&BUF[i]!='\n'&&BUF[i]!='\r';i++){
        if(i==63)return "265bsd.domain.tld";
        host[i]=BUF[i];
    }
    host[i]=0;
    return valid(host)?host:"265bsd.domain.tld";
}
#ifdef CMD_hostname
int entry(void){
    char *name;
    u8 fd,n;
    if(!*args||!strcmp(args,"-s")){
        name=hostname();
        if(*args){
            char *dot=strchr(name,'.');
            if(dot)*dot=0;
        }
        puts65(name);
        flush();
        return 0;
    }
    if(!valid(args))error("usage: hostname [-s] [name]");
    fd=openfile(HOSTFILE,1);
    n=strlen(args);
    memcpy(BUF,args,n);
    BUF[n++]='\n';
    FD=fd;
    COUNT=n;
    if(putfd()!=n)error("hostname: write failed");
    return 0;
}
#else
/* Print selected fields once, in the conventional order. */
static u8 printed;
static void field(const char *s){
    if(printed)emit(' ');
    text(s);
    printed=1;
}
int entry(void){
    char *p=args;
    u8 flags=0;
    while(*p){
        if(*p++!='-'||!*p||*p==' ')goto usage;
        while(*p&&*p!=' '){
            switch(*p++){
            case 's': flags|=1;break;
            case 'n': flags|=2;break;
            case 'r': flags|=4;break;
            case 'v': flags|=8;break;
            case 'm': flags|=16;break;
            case 'a': flags=31;break;
            default: goto usage;
            }
        }
        while(*p==' ')p++;
    }
    if(!flags||flags&1)field(SYSTEM);
    if(flags&2)field(hostname());
    if(flags&4)field(RELEASE);
    if(flags&8)field(VERSION);
    if(flags&16)field(MACHINE);
    emit(10);
    flush();
    return 0;
usage:
    error("usage: uname [-amnrsv]");
    return 2;
}
#endif
