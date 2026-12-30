/* Native PCC frame lowering. The fast path keeps small frames on page
 * one. Large fixed objects share an 8 KiB byte stack per compilation
 * unit. A 16-bit base remains live across recursive calls. */
#include "pccpass.h"
#define MAXAUTO 256
typedef struct {char name[12];u16 offset,size;u8 unit,array;} Auto;
static Auto slots[MAXAUTO];
static u16 bytes,body,objects;
static u16 keptFrom[40],keptTo[40];
static u8 kept;
static u8 scalar(void){return MATCH("char")||MATCH("int")||MATCH("unsigned");}

/* Scan ordinary K&R declarations at function entry. Keep initialized
 * scalars and pointers on page one. Never consume a partial declaration. */
static void declarations(void){
    u8 unit,ptr;
    u16 n,prior,base;
    Auto *a;
    objects=bytes=kept=0;
again:
    for(;;){
        token();body=start;
        if(!scalar())return;
        prior=objects;base=bytes;
        if(MATCH("unsigned")){token();if(!MATCH("int")&&!MATCH("char"))pos=start;}
        unit=MATCH("char")?1:2;
        do{
            token();ptr=MATCH("*");if(ptr)token();
            if(!ident||objects==MAXAUTO)goto stop;
            a=slots+objects++;strcpy(a->name,tok);
            a->offset=bytes;a->unit=unit;a->array=peek()=='[';
            n=1;
            if(a->array){
                token();token();
                n=strtoul(tok,0,0);
                if(!n||peek()!=']')goto stop;
                token();
            }
            if(n>8192/unit||bytes>8192-n*unit)fail("software frame");
            a->size=n*unit;bytes+=a->size;
            token();
            if(ptr||MATCH("="))goto stop;
        }while(MATCH(","));
        if(!MATCH(";"))goto stop;
    }
stop:
    objects=prior;bytes=base;
    /* Preserve complete pointer and initialized declarations on page
     * one even when they precede a large local array. */
    while(*tok&&!MATCH(";")&&!MATCH("}"))token();
    if(MATCH(";")&&kept<40){
        keptFrom[kept]=body;keptTo[kept++]=pos;
        goto again;
    }
}
static void leave(void){
    emit("__sttop=__sttop-");number(bytes);put(';');
}
static void enter(void){
    emit("char *__stfp;int __strv;\nif(__sttop>");
    number(8192-bytes);
    emit("){puts80(\"stack overflow\");return 0;}\n"
         "__stfp=__stmem+__sttop;__sttop=__sttop+");
    number(bytes);emit(";\n");
}
static Auto *local(void){
    u16 i;
    for(i=0;i<objects;i++)if(!strcmp(tok,slots[i].name))return slots+i;
    return 0;
}
static void address(Auto *a){
    emit(a->array?"((":"(*(");emit(a->unit==1?"char":"int");
    emit(" *)(__stfp+");number(a->offset);emit("))");
}
static void run(void){
    u16 save,last=0,begin;
    u8 depth=0,active=0,ret=0,par,i;
    Auto *a;
    EXT&=~4;
    while(1){
        token();
        if(!*tok)break;
        if(MATCH("{")){
            if(!depth++){
                save=pos;declarations();
                active=bytes>64;
                if(active){
                    if(!total)emit("char __stmem[8192];int __sttop;\n");
                    copy(last,save);
                    for(i=0;i<kept;i++)copy(keptFrom[i],keptTo[i]);
                    /* Leave any declarations after the large objects
                     * before the first generated executable statement. */
                    pos=body;
                    while(1){
                        token();
                        if(!scalar()&&!MATCH("static")&&!MATCH("register"))break;
                        while(*tok&&!MATCH(";"))token();
                    }
                    copy(body,start);enter();last=pos=start;
                }else pos=save;
            }
        }else if(MATCH("}")){
            if(!--depth&&active){
                copy(last,start);leave();last=start;active=0;
            }
        }else if(active&&MATCH("return")){
            copy(last,start);emit("{__strv=(");
            if(peek()==';')put('0');
            ret=1;last=pos;
        }else if(active&&ret&&MATCH(";")){
            copy(last,start);emit(");");leave();emit("return __strv;}");last=pos;ret=0;
        }else if(active&&MATCH("sizeof")){
            begin=start;save=pos;token();par=MATCH("(");if(par)token();
            a=local();
            if(!a||(par&&peek()!=')')||(!par&&peek()=='[')){pos=save;continue;}
            if(par)need(")");
            copy(last,begin);number(a->size);last=pos;
        }else if(active&&ident&&(a=local())!=0){
            copy(last,start);address(a);last=pos;
        }
    }
    if(total)copy(last,pos);
}
