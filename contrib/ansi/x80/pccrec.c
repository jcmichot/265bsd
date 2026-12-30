/* Extended record layout. Offsets are byte offsets, including when
 * an integer follows an odd number of chars. Each tag owns a namespace. */
#include "pccpass.h"
static u8 nTags,depth;
static u16 localBase;
static u8 record(void){return MATCH("struct")||MATCH("union");}
static u8 extended(void){
    u16 fields=0,width;
    u8 definitions=0;
    while(1){
        token();if(!*tok)return 0;
        if(!record())continue;
        token();if(ident)token();
        if(!MATCH("{"))continue;
        if(++definitions>8)return 1;
        width=0;
        do{
            token();
            if(MATCH(";")||MATCH(",")){if(++fields>32)return 1;}
            if(MATCH("[")){
                token();
                if(strtoul(tok,0,0)>32)return 1;
                width+=atoi(tok);
                if(width>32)return 1;
            }
        }while(*tok&&!MATCH("}"));
    }
}
static void layout(u8 id,u8 overlap){
    u16 width=0,n;
    u8 unit;
    Entry *e;
    firstMember=count+1;
    token();
    while(!MATCH("}")){
        if(MATCH("unsigned")){token();if(ident&&!MATCH("int")&&!MATCH("char"))pos=start;}
        if(MATCH("long")||MATCH("float")||MATCH("double"))fail("extended wide field");
        unit=MATCH("char")?1:2;
        do{
            token();
            if(MATCH("*")){unit=2;token();}
            if(!ident)fail("fields");
            if(find(tok,id,0))fail("duplicate member");
            e=find(tok,id,1);e->kind=unit;n=unit;
            token();
            if(MATCH("[")){
                token();n=strtoul(tok,0,0);
                if(!n||n>32768u/unit)fail("member size");
                n*=unit;e->kind+=2;need("]");token();
            }
            e->size=n;e->offset=overlap?0:width;
            if(n>32768u-e->offset)fail("record size");
            if(width<e->offset+n)width=e->offset+n;
        }while(MATCH(","));
        if(!MATCH(";"))fail("extended field");
        token();
    }
    firstMember=0;
    e=entry(*(u16*)(PCC_STATE+0x100u+2*(id-1)));e->size=width;touched=1;
}
static void declaration(u8 alias){
    char tag[12];
    u8 id,overlap=MATCH("union"),ptr;
    u16 width;
    Entry *e;
    token();
    if(ident){strcpy(tag,tok);token();}
    else {tag[0]='.';utoa(nTags,tag+1,10);}
    if(MATCH("{")){
        if(nTags>=128)fail("struct tag");
        id=++nTags;e=find(tag,0,1);e->kind=id;
        *(u16*)(PCC_STATE+0x100u+2*(id-1))=count;
        layout(id,overlap);token();
    }
    e=find(tag,0,0);if(!e)fail("struct tag");
    id=e->kind;width=e->size;
    if(MATCH(";"))return;
    if(alias){
        e=find(tok,131,1);strcpy(e->value,tag);need(";");return;
    }
    do{
        ptr=MATCH("*");if(ptr)token();
        if(!ident)fail("record variable");
        e=find(tok,depth?130:129,1);e->kind=id;e->size=ptr?2:width;
        emit(ptr?"char *":"char ");emit(tok);
        if(!ptr){put('[');number(width);put(']');}
        put(';');token();
        if(!MATCH(","))break;
        token();
    }while(1);
    if(!MATCH(";"))fail("record declarator");
}
static Entry *variable(void){
    Entry *e;
    firstMember=localBase;
    e=depth?find(tok,130,0):0;
    firstMember=0;
    return e?e:find(tok,129,0);
}
static u8 expression(u8 sizing){
    char object[12];
    u8 id,kind;
    Entry *e;
    if(sizing&&record()){
        token();e=find(tok,0,0);
        if(!e)fail("unknown tag");
        number(e->size);return 1;
    }
    if(!ident||!(e=variable()))return 0;
    if(peek()=='-'){
        u16 look=pos;
        while(isspace(at(look)))++look;
        if(at(look+1)!='>')return 0;
    }
    if(peek()!='.'&&peek()!='-'){
        if(!sizing)return 0;
        number(e->size);return 1;
    }
    strcpy(object,tok);id=e->kind;
    token();if(MATCH("-"))need(">");
    token();e=find(tok,id,0);if(!e)fail("member");
    if(sizing){number(e->size);return 1;}
    kind=e->kind;
    emit(kind<=2?"(*(":"((");emit(kind&1?"char":"int");
    emit(" *)(");emit(object);put('+');number(e->offset);emit("))");
    return 1;
}
static void run(void){
    u16 last=0,save;
    Entry *e;
    EXT&=~2;
    if(!extended())return;
    pos=0;EXT|=4;
    while(1){
        token();copy(last,start);
        if(!*tok)break;
        if(MATCH("{")&&!depth++)localBase=count+1;
        if(MATCH("}"))--depth;
        if(record())declaration(0);
        else if(MATCH("typedef")){
            save=pos;token();
            if(record())declaration(1);
            else {pos=save;emit("typedef");}
        }else if(MATCH("sizeof")&&peek()=='('){
            save=pos;token();token();
            if(expression(1))need(")");
            else {pos=save;emit("sizeof");}
        }else if(ident&&(e=find(tok,131,0))!=0){
            /* Replay the tag through its declaration code. */
            emit("char ");token();if(!ident)fail("record alias");
            {char tag[12];strcpy(tag,e->value);e=find(tag,0,0);}if(!e)fail("tag alias");
            save=e->size;
            {u8 id=e->kind;e=find(tok,depth?130:129,1);e->kind=id;e->size=save;}
            emit(tok);put('[');number(save);put(']');
        }else if(!expression(0))copy(start,pos);
        last=pos;
    }
}
