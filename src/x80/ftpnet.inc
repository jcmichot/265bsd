#include "lib.h"
#include "stream.h"
#define fs vol
#define text(s) os->print(s)
#define emit(c) os->put(c)
#define flush() os->refresh()
#define key() os->getkey()
#define cwd (*os->cwd)
#define pathbuf os->cwdName
#define POLLS 2
#define ip ((u8*)0x654c)
#define ephemeral() (49152u+(++serialPort&16383))
#define op(id,cmd) operate(CLOSE4,id,0,0)
#define connectto(id,p) operate(OPEN4,id,0,p)
#define sendbuf(id,p,n) operate(SEND4,id,p,n)
#define recvbuf(id,p,n) operate(READ4,id,p,n)
#define sendtext(s) sendbuf(CTRL,s,strlen(s))
static u8 connected,asciiMode,prompting,verbose,activeMode,resumeMode;
static u8 hashMode,bellMode,failed,overflow;
static char INPUT[120],SECRET[120],SAVED[160],FILES[960];
static char RX[512],TX[256],*cursor;
static u8 BUF[512];
static u16 usedNames;
static int getcnet(u8 wait){
    u8 ch;
    return recvbuf(CTRL,&ch,1)?(int)ch:-1;
}
static u8 number4(u16 max,u16 *value){
    char *end;
    u32 n=strtoul(cursor,&end,10);
    if(cursor==end||n>max)return 0;
    cursor=end;*value=n;return 1;
}
static u8 parseip(u8 *addr){
    u16 v;
    u8 i;
    for(i=0;i<4;i++){
        if(!number4(255,&v))return 0;
        addr[i]=v;
        if(i<3&&*cursor++!='.')return 0;
    }
    return !*cursor;
}
static u8 localDir(char *name){
    u16 ino=vol->find(name);
    if(!ino||!(vol->mode(ino)&DIR)||strlen(pathbuf)+strlen(name)+2>=80)return 0;
    if(*name=='/')strcpy(pathbuf,name);
    else {if(strcmp(pathbuf,"/"))strcat(pathbuf,"/");strcat(pathbuf,name);}
    cwd=ino;
    return 1;
}
/* A disconnected interactive client can yield its window to the DNS
 * resolver. Preserve the command until the FTP loop has unwound. */
static char reopen[160];
static u8 needResolver(char *name,char *service){
    char *p;
    if(connected||!*name)return 0;
    for(p=name;*p;p++)if(*p!='.'&&(*p<'0'||*p>'9'))break;
    if(!*p)return 0;
    if(strlen(name)+strlen(service)+16>=sizeof reopen)return 0;
    strcpy(reopen,prompting?"ftpaddr ":"ftpaddr -i ");
    strcat(reopen,name);
    if(*service){strcat(reopen," ");strcat(reopen,service);}
    return 1;
}
