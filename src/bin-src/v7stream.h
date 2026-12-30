/* Each descriptor needs a private buffer because BRK shares one I/O page. */
#include "io.h"
#include "argv.h"
extern void closefd(void);
typedef struct { u8 fd,at,end,bytes[128]; } Reader;
static Reader left,right;
static void attach(Reader *r,char *path){
    r->fd=strcmp(path,"-")?openfile(path,0):0;
    r->at=r->end=0;
}
static void finish(Reader *r){
    if(r->fd){FD=r->fd;closefd();}
}
static int nextbyte(Reader *r){
    if(r->at==r->end){
        r->end=readbuf(r->fd);
        if(!r->end)return -1;
        memcpy(r->bytes,BUF,r->end);
        r->at=0;
    }
    return r->bytes[r->at++];
}
static u8 readline7(Reader *r,char *s,unsigned size){
    int c;
    unsigned n=0;
    while((c=nextbyte(r))>=0 && c!=10){
        if(n+1>=size)error("line too long");
        s[n++]=c;
    }
    s[n]=0;
    return n||c==10;
}
