/* Stream head and tail +N directly. Only tail -N needs a ring buffer. */
#include "io.h"
#ifdef CMD_tail
static char rows[10][512];
static u8 count=10,forward,index,lines;
static u16 len;

static void saveLine(void) {
    rows[index][len]=0;
    len=0;
    if(lines<count)lines++;
    if(++index==count)index=0;
}
#endif
#define block ((char*)0x9d00)  /* Reuse the argument area once openfile has returned. */

int entry(void) {
    char *file=args,*p=args;
#ifndef CMD_tail
    static u16 count=10;
#endif
    static u8 fd,n,i;
#ifdef CMD_tail

    forward=(*p=='+');
#endif
    if((*p=='-'&&p[1])
#ifdef CMD_tail
       ||forward
#endif
    ){
        p++;
        if(*p=='n'&&p[1]==' ')p=split(p);
        if(*p<'0'||*p>'9')error("BAD COUNT");
        count=0;
        while(*p>='0'&&*p<='9'){
#ifdef CMD_tail
            if(count>25||(count==25&&*p>'5'))error("BAD COUNT");
#else
            if(count>6553||(count==6553&&*p>'5'))error("BAD COUNT");
#endif
            count=count*10+(*p++-'0');
        }
#ifdef CMD_tail
        if(*p=='l')p++;
        if(!forward&&count>10)error("BAD COUNT");
#endif
        if(*p&&*p!=' ')error("BAD COUNT");
        file=split(p);
    }
    fd=openfile((*file=='-'&&!file[1])?"":file,0);
#ifdef CMD_tail
    if(forward){if(count)count--;}
    else if(!count)return 0;
#else
    if(!count)return 0;
#endif
    while((n=readbuf(fd))!=0){
        /* A flush overwrites the shared BRK I/O window. */
        memcpy(block,BUF,n);
        for(i=0;i<n;i++){
#ifdef CMD_tail
            if(forward){
                if(!count)emit(block[i]);
                else if(block[i]==10)count--;
            }else if(block[i]!=10){
                if(len==sizeof(rows[0])-1)error("LINE LIMIT");
                rows[index][len++]=block[i];
            }else{
                saveLine();
            }
#else
            emit(block[i]);
            if(block[i]==10&&!--count){flush();return 0;}
#endif
        }
    }
#ifdef CMD_tail
    if(len)saveLine();
    if(lines<count)index=0;
    while(lines--){
        puts65(rows[index]);
        if(++index==count)index=0;
    }
#endif
    flush();
    return 0;
}
