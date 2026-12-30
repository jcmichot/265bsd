#include "io.h"
#include "call.h"
#define evalerror error
static u8 curtok,lasttok,noeval,depth;
static long tokval;
static char *cursor;

static long nested(void){
    long value;
    if(++depth>2)error("nesting limit");
    value=bankCall(0,expcomma);
    depth--;
    return value;
}
static void readtok(void){
    static const char pairs[]="==!=<=>=&&||<<>>**";
    static const u8 tokens[]={EQEQ,NEQ,LEQ,GEQ,LAND,LOR,LSH,RSH,POWER};
    u8 i;
    while(*cursor==' '||*cursor==9)cursor++;
    curtok=*cursor;
    if(!curtok)return;
    if(curtok>='0'&&curtok<='9'){
        tokval=0;
        while(*cursor>='0'&&*cursor<='9')tokval=10*tokval+(*cursor++-'0');
        curtok=NUM;
        return;
    }
    for(i=0;i<sizeof(tokens);i++)if(!strncmp(cursor,pairs+2*i,2)){
        curtok=tokens[i];cursor+=2;return;
    }
    cursor++;
}
int entry(void){
    long result;
    u8 unary=0;
    for(cursor=args;*cursor;cursor++)
        if(strchr("+-!~",*cursor)&&++unary>12)error("unary limit");
    cursor=args;
    if(!strncmp(args,"-t ",3))cursor+=3;
    readtok();
    result=bankCall(0,expcomma);
    if(curtok)error("extra token");
    if(!strncmp(args,"-t ",3))return result==0;
    if(result<0)emit('-');
    number(result<0?0UL-(u32)result:(u32)result);
    emit(10);
    flush();
    return 0;
}
