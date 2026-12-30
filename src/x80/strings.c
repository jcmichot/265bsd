/* Stream ASCII runs from a file, disk or shell pipe. Only the prefix
 * needed to decide whether a run qualifies is kept in memory. */
#include "v7input.h"
static u8 prefix[512],chunk[128],radix,showName;
static u16 minimum=4;
static void offset80(u32 value){
    char digits[12];
    u8 n=0;
    do{
        digits[n++]="0123456789abcdef"[value%radix];
        value/=radix;
    }while(value);
    while(n<7)digits[n++]=' ';
    while(n)putchar(digits[--n]);
    putchar(' ');
}
static int scan(char *name){
    u16 i,run=0;
    int n;
    u8 c;
    source=available=indexIn=0;
    position=limit=0;
    if(!openInput(name))return 1;
    while((n=readInput(chunk,sizeof(chunk)))>0){
        if(REG(0xc000)==0x83){REG(0xc010)=0;return 130;}
        for(i=0;i<n;i++){
            c=chunk[i];
            if(c==9||(c>=32&&c<=126)){
                if(run==minimum)putchar(c);
                else{
                    prefix[run++]=c;
                    if(run==minimum){
                        u16 j;
                        if(showName){outs(name?name:"stdin");outs(": ");}
                        if(radix)offset80(position-n+i+1-run);
                        for(j=0;j<run;j++)putchar(prefix[j]);
                    }
                }
            }else{
                if(run==minimum)putchar(10);
                run=0;
            }
        }
    }
    if(run==minimum)putchar(10);
    return n<0;
}
int program(int argc,char **argv){
    int i=1,bad=0,rc;
    char *s;
    while(i<argc&&argv[i][0]=='-'&&argv[i][1]){
        s=argv[i++]+1;
        if(!strcmp(s,"-"))break;
        if(!strcmp(s,"a"))continue;
        if(!strcmp(s,"f")){showName=1;continue;}
        if(!strcmp(s,"o")){radix=8;continue;}
        if(!strcmp(s,"t")&&i<argc){
            s=argv[i++];
            if(!strcmp(s,"x"))radix=16;
            else if(!strcmp(s,"d"))radix=10;
            else if(!strcmp(s,"o"))radix=8;
            else goto usage;
            continue;
        }
        if(!strcmp(s,"n")&&i<argc)s=argv[i++];
        minimum=0;
        while(*s){
            if(*s<'0'||*s>'9')goto usage;
            minimum=minimum*10+(*s++-'0');
            if(minimum>sizeof(prefix))goto usage;
        }
        if(!minimum)goto usage;
    }
    do{
        s=i<argc&&strcmp(argv[i],"-")?argv[i]:0;
        rc=scan(s);
        if(rc==130)return rc;
        if(rc){outs(s?s:"stdin");puts80(": read error");bad=1;}
    }while(++i<argc);
    return bad;
usage:
    puts80("usage: strings [-a] [-f] [-n 1..512] [-t d|o|x] [-o] [file ...]");
    return 2;
}
