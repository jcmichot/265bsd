/* Adapted from V7 comm.c and cmp.c. See contrib/v7 and LICENSE-Caldera.txt. */
#ifdef CMD_comm
#define PROGRAM_NAME "comm"
#else
#define PROGRAM_NAME "cmp"
#endif
#include "v7stream.h"
#ifdef CMD_comm
static char a[512],b[512];
static u8 hide[3];
static void wr(char *s,u8 column){
    u8 i;
    if(hide[column])return;
    for(i=0;i<column;i++)if(!hide[i])emit(9);
    puts65(s);
}
static int program(int argc,char **argv){
    int d;
    u8 x,y;
    char *p;
    if(argc>1 && argv[1][0]=='-' && argv[1][1]){
        for(p=argv[1]+1;*p;p++){
            if(*p<'1'||*p>'3')error("comm: illegal flag");
            hide[*p-'1']=1;
        }
        argv++;argc--;
    }
    if(argc!=3)error("usage: comm [-123] file1 file2");
    attach(&left,argv[1]);attach(&right,argv[2]);
    x=readline7(&left,a,sizeof(a));y=readline7(&right,b,sizeof(b));
    while(x||y){
        d=!x?1:!y?-1:strcmp(a,b);
        wr(d>0?b:a,d==0?2:d>0?1:0);
        if(d<=0)x=readline7(&left,a,sizeof(a));
        if(d>=0)y=readline7(&right,b,sizeof(b));
    }
    return 0;
}
#else
static void skip(Reader *r,char *s){
    char *end;
    u32 count=strtoul(s,&end,*s=='0'?8:10);
    if(*end)error("cmp: invalid skip");
    while(count--)if(nextbyte(r)<0)error("cmp: EOF");
}
static void octet(int c){
    char oct[5];
    utoa(c,oct,8);emit(' ');text(oct);
}
static int program(int argc,char **argv){
    u8 silent=0,list=0,differ=0;
    int a,b;
    u32 pos=0,line=1;
    if(argc>1 && !strcmp(argv[1],"-s")){silent=1;argv++;argc--;}
    if(argc>1 && !strcmp(argv[1],"-l")){list=1;argv++;argc--;}
    if(argc<3||argc>5)error("usage: cmp [-sl] file1 file2 [skip1 [skip2]]");
    attach(&left,argv[1]);attach(&right,argv[2]);
    if(argc>3)skip(&left,argv[3]);
    if(argc>4)skip(&right,argv[4]);
    for(;;){
        a=nextbyte(&left);b=nextbyte(&right);pos++;
        if(a!=b){
            if(silent)return 1;
            if(a<0||b<0){text("cmp: EOF on ");puts65(argv[a<0?1:2]);return 1;}
            if(!list){text("DIFFER BYTE ");number(pos);text(" line ");number(line);emit(10);return 1;}
            differ=1;number(pos);octet(a);octet(b);emit(10);
        }
        if(a<0)return differ;
        if(a==10)line++;
    }
}
#endif
