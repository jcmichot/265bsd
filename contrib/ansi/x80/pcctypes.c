/* Translate long C names to reproducible 40-bit external names before
 * the legacy 12-byte assembler ABI. Remember the original offset for
 * collision checks inside each translation unit. */
#include "pccpass.h"
static u16 aliases;
static void shorten(void){
    static char hex[]="0123456789abcdef";
    u16 a=5381,b=7,i;
    u8 c=1,j;
    Entry *e;
    if(!ident||pos-start<=11)return;
    for(i=start;i<pos;i++){
        j=at(i);a=a*33+j;b=(b*251)^j;c=c*17+j;
    }
    tok[0]='_';
    for(j=0;j<4;j++){
        tok[1+j]=hex[a&15];a>>=4;
        tok[5+j]=hex[b&15];b>>=4;
    }
    tok[9]=hex[c&15];tok[10]=hex[c>>4];tok[11]=0;
    e=find(tok,1,0);
    if(!e){e=find(tok,1,1);e->offset=start;e->size=pos-start;}
    else {
        if(e->size!=pos-start)fail("name collision");
        for(j=0;j<e->size;j++)if(at(start+j)!=at(e->offset+j))fail("name collision");
    }
}
static void next(void){token();shorten();}
static Entry *defineAlias(void){
    if(!ident||aliases>=512)fail("aliases");
    ++aliases;
    return find(tok,2,1);
}
static void enumeration(void){
    u16 v=0;
    Entry *e;
    next();if(ident)next();
    if(!MATCH("{")){emit("int ");pos=start;return;}
    next();
    while(!MATCH("}")){
        e=defineAlias();next();
        if(MATCH("=")){
            next();v=0;
            if(MATCH("-")){next();v=0-atoi(tok);}
            else if(isdigit(*tok))v=strtoul(tok,0,0);
            else fail("enum value");
            next();
        }
        e->kind=1;e->offset=v++;
        if(MATCH(","))next();
        else if(!MATCH("}"))fail("enum list");
    }
    if(peek()==';')next();else emit("int ");
}
static void alias(void){
    char type[12],tag[12];
    u8 ptr=0;
    Entry *e;
    next();*tag=0;
    strcpy(type,tok);
    if(MATCH("struct")||MATCH("union")){
        next();strcpy(tag,tok);
    }else if(MATCH("unsigned")){
        next();if(!MATCH("int"))pos=start;
    }else if((e=find(tok,2,0))!=0)strcpy(type,e->value);
    next();if(MATCH("*")){ptr=1;next();}
    e=defineAlias();strcpy(e->value,type);e->kind=ptr?3:2;
    if(*tag){
        e->kind=type[0]=='s'?4:5;
        strcpy(e->value,tag);
        if(ptr)e->kind+=2;
    }
    need(";");
}
static void run(void){
    u16 last=0,n=0;
    u8 extended=0,member=0;
    Entry *e;
    /* Leave ordinary declarations to the existing parser. */
    while(1){
        token();if(!*tok)break;
        if(ident&&pos-start>11)extended=1;
        if(MATCH("typedef"))++n;
        if(MATCH("enum")){
            token();if(ident)token();
            if(MATCH("{"))while(*tok&&!MATCH("}")){token();if(ident)++n;}
        }
    }
    if(!extended&&n<=16)return;
    pos=0;
    while(1){
        next();copy(last,start);
        if(!*tok)break;
        if(MATCH("typedef")&&n>16)alias();
        else if(MATCH("enum")&&n>16)enumeration();
        else if(ident&&!member&&aliases&&(e=find(tok,2,0))!=0){
            if(e->kind==1)number(e->offset);
            else{
                if(e->kind>=4)emit(e->kind&1?"union ":"struct ");
                emit(e->value);if(e->kind==3||e->kind>=6)put('*');
            }
        }else if(ident)emit(tok);
        else copy(start,pos);
        member=MATCH(".")||MATCH(">");
        last=pos;
    }
}
