/* V7 split.c using the 2.65BSD streaming descriptor ABI. */
#define PROGRAM_NAME "split"
#include "v7stream.h"
static char name[48],block[128];
static void send(u8 fd,u8 n){
    FD=fd;COUNT=n;memcpy(BUF,block,n);
    {u8 actual=putfd(); if(actual!=n){number(actual);emit(47);number(n);error(" split: write error");}}
}
static int program(int argc,char **argv){
    char *source="-",*prefix="x",*tail;
    u16 limit=1000,lines=0,index=0;
    u8 out=255,k=0;
    int c;
    if(argc>1&&argv[1][0]=='-'&&argv[1][1]){
        limit=atoi(argv[1]+1);
        if(!limit)error("split: invalid count");
        argc--;argv++;
    }
    if(argc>3)error("usage: split [-lines] [file|- [prefix]]");
    if(argc>=2)source=argv[1];
    if(argc==3)prefix=argv[2];
    tail=strrchr(prefix,'/');
    if(strlen(prefix)>45||strlen(tail?tail+1:prefix)>12)error("split: prefix too long");
    strcpy(name,prefix);tail=name+strlen(name);attach(&left,source);
    while((c=nextbyte(&left))>=0){
        if(out==255){
            if(index>=676)error("split: suffix exhausted");
            tail[0]='a'+index/26;tail[1]='a'+index%26;index++;
            /* Exclusive create protects both the input and existing parts. */
            out=openfile(name,2);
        }
        block[k++]=c;
        if(k==128){send(out,k);k=0;}
        if(c==10&&++lines==limit){
            if(k)send(out,k);
            FD=out;closefd();out=255;k=lines=0;
        }
    }
    if(k)send(out,k);
    if(out!=255){FD=out;closefd();}
    return 0;
}
