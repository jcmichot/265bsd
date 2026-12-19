#include "lib.h"
#include "mb.h"
static unsigned visits;
static unsigned odd(unsigned n);
#pragma code-name(push,"MB0")
static unsigned even(unsigned n){
    visits++;
    if(!n)return 3;
    return mbcall(1,odd,n-1)+2;
}
#pragma code-name(pop)
#pragma code-name(push,"MB1")
static unsigned odd(unsigned n){
    visits++;
    if(!n)return 7;
    return mbcall(0,even,n-1)+5;
}
#pragma code-name(pop)

static u8 srcbuf[1030],destbuf[1030];
int mbmain(int argc,char **argv){
    mbptr a,b,stale;
    u32 capacity=mbfreebytes();
    u16 i;
    if(argc>1 && !strcmp(argv[1],"depth")){
        mbcall(0,even,15);
        if(!mberror())return 1;
        puts80("depth rejected");return 0;
    }
    if(mbcall(0,even,8)!=31 || visits!=9 || mberror())return 2;
    puts80("nested modules OK");
    a=mbcalloc(2,4096);
    if(!a||mbsize(a)!=8192 || mbcalloc(65536UL,65536UL))return 11;
    for(i=0;i<sizeof(srcbuf);i++)srcbuf[i]=i*3+2;
    if(!mbwrite(a+4050,srcbuf,sizeof(srcbuf))||
       !mbmove(a+4077,a+4050,sizeof(srcbuf))||
       !mbread(a+4077,destbuf,sizeof(srcbuf))||
       memcmp(srcbuf,destbuf,sizeof(srcbuf)))return 12;
    if(mbrealloc(a,capacity+1)||mbsize(a)!=8192||
       mbrealloc(a,4096)!=a||mbrealloc(a,capacity)!=a||
       !mbread(a+4077,destbuf,19)||memcmp(srcbuf,destbuf,19)||
       !mbfree(a)||mbfreebytes()!=capacity)return 13;
    puts80("bank resize and move OK");
    a=mballoc(4096); b=mballoc(4096);
    if(!a || !b || !mbfree(a))return 3;
    stale=a;
    a=mballoc(capacity-4096);
    if(!a || mballoc(1) || mbread(stale,srcbuf,1))return 4;
    for(i=0;i<sizeof(srcbuf);i++)srcbuf[i]=i*7+1;
    if(!mbwrite(a+4090,srcbuf,sizeof(srcbuf)) ||
       !mbread(a+4090,destbuf,sizeof(destbuf)) ||
       memcmp(srcbuf,destbuf,sizeof(srcbuf)))return 5;
    if(capacity>=73728UL){
        if(!mbwrite(a+65530UL,srcbuf,sizeof(srcbuf)) ||
           !mbread(a+65530UL,destbuf,sizeof(destbuf)) ||
           memcmp(srcbuf,destbuf,sizeof(srcbuf)))return 6;
        puts80("64K boundary OK");
    }
    if(!mbwrite(a+capacity-4097,srcbuf,1) ||
       mbwrite(a+capacity-4097,srcbuf,2) ||
       !mbread(a+capacity-4097,destbuf,1) || *destbuf!=*srcbuf)return 7;
    if(mbfree(a+1) || !mbfree(a) || mbfree(a) || !mbfree(b))return 8;
    a=mballoc(capacity);
    if(!a || !mbread(a+4090,destbuf,sizeof(destbuf)))return 9;
    for(i=0;i<sizeof(destbuf);i++)if(destbuf[i])return 10;
    mbfree(a);
    dec80(capacity,1);puts80(" bytes multi-bank OK");
    return 0;
}
