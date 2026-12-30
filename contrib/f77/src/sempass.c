/* Pass 3: semantic lowering of normalized declarations and supported expressions. Consume the lexer payloads in the order certified by the LALR
 * shift trace, reject unsupported statements, and emit typed postfix IR.
 * The upstream V7 dispatch/actions remain the reference for later work.
 * No generated C or PCC representation is used in this pass. */
#include "passio.h"
#ifdef F77_OVERLAY
#include "brk32.h"
#endif
#include "v7tokens.h"
#include "lrtables.h"
#include "semir.h"

/* Program units are discarded after END. Only routine signatures survive. */
#define MAX_ARGS 6
#define MAX_ROUTINES 64
#define MAX_LABELS 1024
#define MAX_DO 4
typedef struct { char name[7]; unsigned int extent,dim[7]; unsigned char rank,type,formal,defined,result; unsigned int next; } Symbol;
typedef struct { char name[7]; unsigned int types; unsigned char arity,known,defined,result; } Routine;
typedef struct { unsigned long number; unsigned char flags; } Label;
#ifdef F77_FAR
#include "fartable.h"
static FarTable sym_store,routine_store,label_store;
static unsigned char sym_map[64],routine_map[4],label_map[16];
/* Keep the table address in one shared accessor, not at every call site. */
static Symbol *sym_at(unsigned int id){return (Symbol*)table_at(&sym_store,id);}
static Symbol *sym_write(unsigned int id){return (Symbol*)table_write(&sym_store,id);}
static Routine *rou_at(unsigned int id){return (Routine*)table_at(&routine_store,id);}
static Routine *rou_write(unsigned int id){return (Routine*)table_write(&routine_store,id);}
static Label *lab_at(unsigned int id){return (Label*)table_at(&label_store,id);}
static Label *lab_write(unsigned int id){return (Label*)table_write(&label_store,id);}
#define SYM(i) (*sym_at(i))
#define ROUT(i) (*rou_at(i))
#define LABEL(i) (*lab_at(i))
#define SYMW(i) (*sym_write(i))
#define ROUTW(i) (*rou_write(i))
#define LABELW(i) (*lab_write(i))
#else
static Symbol symtab[IR_SYMBOLS];
static Routine routines[MAX_ROUTINES];
static Label labels[MAX_LABELS];
#define SYM(i) symtab[i]
#define ROUT(i) routines[i]
#define LABEL(i) labels[i]
#define SYMW(i) SYM(i)
#define ROUTW(i) ROUT(i)
#define LABELW(i) LABEL(i)
#endif
#ifdef F77_FAR
static unsigned int *buckets;
#else
static unsigned int buckets[32];
#endif
static unsigned char hash_name(const char *p)
{
    unsigned char h=0;
    while(*p)h=(unsigned char)((h<<3)^h^*p++);
    return h&31;
}
static unsigned long dots[MAX_DO];
static unsigned int nsym,nlabel;
static unsigned char nroutine,ndos,nifs,nformal,phase,main_seen;
static int current;
static unsigned char function_calls;
static PassInput tokfile,trcfile;
static PassOutput irfile;
static int look;
static char payload[11];

static int magic(PassInput *in,const char *s)
{
    unsigned char i;
    for(i=0;i<4;i++)if(in_byte(in)!=(unsigned char)s[i])return 0;
    return 1;
}

/* f77parse certifies the complete token stream before native lowering.
 * Host/debug builds also replay the shift trace as an independent oracle.
 * The native driver still requires an F7R1 trace header. */
#ifndef F77_X80
static int match_shift(int code)
{
    int kind,lo,hi;
    unsigned int rule;
    for(;;){
        kind=in_byte(&trcfile);lo=in_byte(&trcfile);hi=in_byte(&trcfile);
        if(lo<0||hi<0)return 0;
        rule=(unsigned int)lo+((unsigned int)hi<<8);
        if(kind=='R'){
            if(rule==0||rule>=YYLEN_COUNT)return 0;
            continue;
        }
        if(code==0)return kind=='E'&&rule==0&&in_byte(&trcfile)==-1;
        return kind=='S'&&rule==(unsigned int)code;
    }
}

#endif
static int advance(void)
{
    int code,len,c,i;
    code=in_byte(&tokfile);len=in_byte(&tokfile);
    if(code<0||code>95||len<0||len>10)return 0;
    if(code==SLABEL){if(len!=5)return 0;}
    else if(code==SNAME){if(len<1||len>6)return 0;}
    else if(code==SICON||code==SRCON||code==SDCON){if(!len)return 0;}
    else if(len)return 0;
    for(i=0;i<len;i++){
        c=in_byte(&tokfile);
        if(c<0)return 0;
        if(code==SNAME&&((c>='A'&&c<='Z')||(i==1&&c=='$'))){}
        else if((code==SRCON||code==SDCON)&&(c=='.'||c=='E'||c=='D'||c=='+'||c=='-')){}
        else if((code==SNAME&&i==0)||c<'0'||c>'9')return 0;
        payload[i]=(char)c;
    }
    payload[len]=0;
    if(code==0&&in_byte(&tokfile)!=-1)return 0;
#ifndef F77_X80
    if(!match_shift(code))return 0;
#endif
    look=code;
    return 1;
}

static int find_symbol(void)
{
    unsigned int i=buckets[hash_name(payload)];
    while(i!=65535u){
        if(!strcmp(SYM(i).name,payload))return i;
        i=SYM(i).next;
    }
    return -1;
}

static int sem_emit(unsigned char opcode,unsigned long value)
{
    return ir_write(&irfile,opcode,value);
}

/* Bounded recursive precedence parser, outputting postfix immediately. */
static int take(int code){return look==code&&advance();}
static int read_number(unsigned long *v)
{
    char *p;
    if(look!=SICON)return 0;
    *v=0;
    for(p=payload;*p;++p){
        if(*v>214748364UL||(*v==214748364UL&&*p>'7'))return 0;
        *v=*v*10UL+(unsigned long)(*p-'0');
    }
    return advance();
}
static int expression(unsigned char depth);
static int precedence(unsigned char depth,unsigned char minimum);
static int routine(void);
static int routine_named(const char *name);
static int signature(int id,unsigned char arity,unsigned int types,unsigned char result);
/* Column-major linearization: i + (j-1)*d1 + (k-1)*d1*d2. */
static int subscripts(int id,unsigned char depth)
{
    unsigned char i;
    unsigned int stride=1;
    if(!take(SLPAR)||!expression(depth+1))return 0;
    for(i=1;i<SYM(id).rank;i++){
        stride*=SYM(id).dim[i-1];
        if(!take(SCOMMA)||!expression(depth+1)||!sem_emit(IR_CONST,1)||
           !sem_emit(IR_SUB,0)||!sem_emit(IR_CONST,stride)||
           !sem_emit(IR_MUL,0)||!sem_emit(IR_ADD,0))return 0;
    }
    return take(SRPAR);
}
static unsigned char typebits(unsigned char t)
{
    return t==2?0:t==4?1:t==5?2:3;
}
/* Non-recursive copy-in/copy-out scalar ABI. Duplicate actuals are
 * rejected rather than silently implementing incorrect alias semantics. */
static int arguments(int id,unsigned char result)
{
    unsigned char arity=0,i;
    unsigned int actual[MAX_ARGS];
    unsigned int types=0;
    int k;
    if(look==SLPAR){
        if(!advance())return 0;
        if(look!=SRPAR)for(;;){
            if(arity==MAX_ARGS||look!=SNAME||(k=find_symbol())<0||SYM(k).extent||
               SYM(k).result||SYM(k).type==3||!advance())return 0;
            for(i=0;i<arity;i++)if(actual[i]==(unsigned int)k)return 0;
            actual[arity]=(unsigned int)k;
            types|=(unsigned int)typebits(SYM(k).type)<<(2*arity);
            if(!sem_emit(IR_ARG,(unsigned long)k|((unsigned long)SYM(k).defined<<16)))return 0;
            SYMW(k).defined=1;++arity;
            if(look!=SCOMMA)break;
            if(!advance())return 0;
        }
        if(!take(SRPAR))return 0;
    }
    return signature(id,arity,types,result)&&sem_emit(result?IR_FCALLEND:IR_CALLEND,id);
}

static int unary(unsigned char depth)
{
    unsigned long v;
    int id,neg,r;
    unsigned char i,n,t;
    char fname[7];
    if(depth>10)return 0;
    if(look==STRUE||look==SFALSE){
        v=look==STRUE;return advance()&&sem_emit(IR_BOOL,v);
    }
    if(look==SNOT)return advance()&&precedence(depth+1,4)&&sem_emit(IR_NOT,0);
    if(look==SPLUS||look==SMINUS){
        neg=look==SMINUS;
        return advance()&&precedence(depth+1,7)&&(!neg||sem_emit(IR_NEG,0));
    }
    if(look==SLPAR)return advance()&&expression(depth+1)&&take(SRPAR);
    if(look==SICON)return read_number(&v)&&sem_emit(IR_CONST,v);
    if(look==SRCON||look==SDCON){
        n=(unsigned char)strlen(payload);t=look==SRCON?5:8;
        if(!sem_emit(IR_FP_CONST,(unsigned long)n|((unsigned long)t<<8)))return 0;
        for(i=0;i<n;i++)if(!out_byte(&irfile,payload[i]))return 0;
        return advance();
    }
    if(look!=SNAME)return 0;
    id=find_symbol();
    if(id<0){
        if(!strcmp(payload,"ABS"))r=1;
        else if(!strcmp(payload,"MOD"))r=2;
        else return 0;
        if(!advance()||!take(SLPAR)||!expression(depth+1))return 0;
        if(r==2&&(!take(SCOMMA)||!expression(depth+1)))return 0;
        return take(SRPAR)&&sem_emit(IR_INTRINSIC,r);
    }
    strcpy(fname,payload);
    if(!advance())return 0;
    if(SYM(id).extent)
        return SYM(id).defined&&subscripts(id,depth)&&sem_emit(IR_ALOAD,id);
    if(look==SLPAR&&!SYM(id).result){
        r=routine_named(fname);
        if(r<0||r==current||function_calls++)return 0;
        return sem_emit(IR_FCALL,r)&&arguments(r,SYM(id).type);
    }
    return SYM(id).defined&&sem_emit(IR_LOAD,id);
}
/* Precedence climbing: .EQV., .OR., .AND., relation, +/-,
 * multiply/divide, power. Power is right associative. */
static const unsigned char operators[]={IR_ADD,IR_SUB,IR_MUL,IR_DIV,IR_POWER,0,
    IR_AND,IR_OR,IR_NEQV,IR_EQV,0,IR_EQ,IR_LT,IR_GT,IR_LE,IR_GE,IR_NE};
static const unsigned char priorities[]={5,5,6,6,7,0,3,2,1,1,0,4,4,4,4,4,4};
static int precedence(unsigned char depth,unsigned char minimum)
{
    unsigned char k,p,op;
    if(depth>10||!unary(depth))return 0;
    while(look>=SPLUS&&look<=SNE){
        k=look-SPLUS;p=priorities[k];op=operators[k];
        if(!op||p<minimum)break;
        if(!advance()||!precedence(depth+1,p+(op!=IR_POWER))||!sem_emit(op,0))return 0;
    }
    return 1;
}
static int expression(unsigned char depth){return precedence(depth,1);}
static int condition(void){return take(SLPAR)&&expression(0)&&take(SRPAR);}
/* The overlay is loaded once by the resident driver; data stays resident. */
#ifdef F77_OVERLAY
#pragma code-name ("OV0")
#endif
static int add_symbol(void)
{
    unsigned char h;
    if(look!=SNAME||nsym>=IR_SYMBOLS||find_symbol()>=0)return -1;
    h=hash_name(payload);
    memset(&SYMW(nsym),0,sizeof(Symbol));
    strcpy(SYMW(nsym).name,payload);
    SYMW(nsym).next=buckets[h];buckets[h]=nsym;
    return nsym++;
}
static int routine_named(const char *name)
{
    unsigned char i;
    for(i=0;i<nroutine;i++)if(!strcmp(name,ROUT(i).name))return i;
    if(nroutine==MAX_ROUTINES)return -1;
    memset(&ROUTW(nroutine),0,sizeof(Routine));
    strcpy(ROUTW(nroutine).name,name);
    return nroutine++;
}
static int routine(void){return look==SNAME?routine_named(payload):-1;}
static int signature(int id,unsigned char arity,unsigned int types,unsigned char result)
{
    Routine *r=&ROUTW(id);
    if(r->known)return r->arity==arity&&r->types==types&&r->result==result;
    r->arity=arity;r->types=types;r->result=result;r->known=1;return 1;
}
static int label(unsigned long v,unsigned char flag)
{
    unsigned int i;
    if(!v||v>99999UL)return 0;
    for(i=0;i<nlabel;i++)if(LABEL(i).number==v)break;
    if(i==nlabel){
        if(nlabel==MAX_LABELS)return 0;
        ++nlabel;LABELW(i).number=v;LABELW(i).flags=0;
    }
    if(flag==2&&(LABEL(i).flags&2))return 0;
    LABELW(i).flags|=flag;return 1;
}
/* A$0001-style names are injected by f77share, never by f77lex.
 * The first letter retains the user's implicit typing rule. */
static unsigned int storage_key(const char *p)
{
    unsigned int key=0;
    if(p[1]!='$'||p[2]<'0'||p[2]>'9')return 0;
    for(p+=2;*p;++p)key=key*10+*p-'0';
    return key;
}
static int body(void)
{
    unsigned int i;
    unsigned int types=0,key;
    unsigned long v;
    Symbol *s;
    if(phase==2)return 1;
    if(phase!=1)return 0;
    for(i=0;i<nsym;i++){
        s=&SYM(i);
        if(!s->type)return 0;
        if(i<nformal&&s->type==3)return 0;
        if(i<nformal)types|=(unsigned int)typebits(s->type)<<(2*i);
    }
    if(current>=0&&!signature(current,nformal,types,ROUT(current).result))return 0;
    if(!nformal&&!sem_emit(IR_BODY,0))return 0;
    for(i=0;i<nsym;i++){
        s=&SYM(i);
        v=(unsigned long)i|((unsigned long)s->type<<IR_TYPE_SHIFT)|
            ((unsigned long)s->formal<<IR_FORMAL_SHIFT)|((unsigned long)s->result<<IR_RESULT_SHIFT)|((unsigned long)s->extent<<16);
        key=storage_key(s->name);
        if(key){
            if(s->extent||s->formal||s->result)return 0;
            v|=IR_STATIC|((unsigned long)key<<16);
        }
        if(!sem_emit(IR_DECL,v))return 0;
        if(i+1==nformal&&!sem_emit(IR_BODY,0))return 0;
    }
    phase=2;
    return 1;
}
static int jump(void)
{
    unsigned long v;
    return take(SGOTO)&&read_number(&v)&&label(v,1)&&sem_emit(IR_GOTO,v);
}
static int statement(void)
{
    int id,k;
    unsigned int i;
    unsigned char type=0,rank,ftype=0;
    unsigned int total;
    char fname[7];
    unsigned long v=0,lab=0;
    char *p;
    if(look!=SLABEL)return 0;
    for(p=payload;*p;++p)lab=lab*10UL+(*p-'0');
    if(!advance())return 0;
    k=look;function_calls=0;
    if(k==SINTEGER||k==SREAL||k==SDOUBLE||k==SLOGICAL){
        type=k==SINTEGER?4:k==SREAL?5:k==SLOGICAL?3:8;
        if(!advance())return 0;
        if(look==SSTAR){
            if(type!=4||!advance()||!read_number(&v)||v!=2)return 0;
            type=2;
        }
        if(look==SFUNCTION){ftype=type;k=SFUNCTION;}
    }
    if(k==SPROGRAM||k==SSUBROUTINE||k==SFUNCTION){
        if(phase||lab||!advance()||(k==SFUNCTION&&(!ftype||ftype==3)))return 0;
        for(i=0;i<32;i++)buckets[i]=65535u;
        nsym=nformal=nlabel=ndos=nifs=0;
        current=-1;phase=1;
        if(k==SPROGRAM){
            if(main_seen||!take(SNAME))return 0;
            main_seen=1;return sem_emit(IR_BEGIN,0);
        }
        if((current=routine())<0||ROUT(current).defined)return 0;
        strcpy(fname,payload);
        if(ROUT(current).known&&ROUT(current).result!=ftype)return 0;
        ROUTW(current).result=ftype;
        if(!advance())return 0;
        ROUTW(current).defined=1;
        if(look==SLPAR){
            if(!advance())return 0;
            if(look!=SRPAR)for(;;){
                if(nformal==MAX_ARGS||(id=add_symbol())<0||!advance())return 0;
                SYMW(id).formal=SYMW(id).defined=1;++nformal;
                if(look!=SCOMMA)break;
                if(!advance())return 0;
            }
            if(!take(SRPAR))return 0;
        }
        if(ftype){
            unsigned char h=hash_name(fname);
            if(nsym>=IR_SYMBOLS)return 0;
            memset(&SYMW(nsym),0,sizeof(Symbol));
            strcpy(SYMW(nsym).name,fname);
            SYMW(nsym).next=buckets[h];buckets[h]=nsym;
            SYMW(nsym).result=1;SYMW(nsym++).type=ftype;
        }
        return sem_emit(IR_ROUTINE,(unsigned long)current|((unsigned long)nformal<<8)|
                        ((unsigned long)ftype<<16));
    }
    if(type){
        if(phase!=1||lab)return 0;
        for(;;){
            if(look!=SNAME)return 0;
            id=find_symbol();
            if(id<0)id=add_symbol();
            if(id<0||SYM(id).type||!advance())return 0;
            SYMW(id).type=type;
            if(storage_key(SYM(id).name))SYMW(id).defined=1;
            if(look==SLPAR){
                if(SYM(id).formal||!advance())return 0;
                total=1;rank=0;
                for(;;){
                    if(rank==7||!read_number(&v)||!v||v>1024||v>1024/total)return 0;
                    total*=(unsigned int)v;SYMW(id).dim[rank++]=(unsigned int)v;
                    if(look!=SCOMMA)break;
                    if(!advance())return 0;
                }
                if(!take(SRPAR))return 0;
                SYMW(id).rank=rank;SYMW(id).extent=total;SYMW(id).defined=1;
            }
            if(look!=SCOMMA)break;
            if(!advance())return 0;
        }
        return 1;
    }
    if(!body())return 0;
    if(lab&&(!label(lab,2)||!sem_emit(IR_LABEL,lab)))return 0;
    if(ndos&&lab==dots[ndos-1]&&k!=SCONTINUE)return 0;
    switch(k){
    case SLET:
        if(!advance()||look!=SNAME||(id=find_symbol())<0||!advance())return 0;
        if(SYM(id).extent&&!subscripts(id,0))return 0;
        if(!take(SEQUALS)||!expression(0))return 0;
        SYMW(id).defined=1;
        return sem_emit(SYM(id).extent?IR_ASTORE:IR_STORE,id);
    case SPRINT:
        return advance()&&take(SSTAR)&&take(SCOMMA)&&expression(0)&&sem_emit(IR_PRINT,0);
    case SGOTO:return jump();
    case SLOGIF:
        if(!advance()||!condition()||!sem_emit(IR_IF,0))return 0;
        if(look==STHEN){++nifs;return advance();}
        return jump()&&sem_emit(IR_ENDIF,0);
    case SELSEIF:return nifs&&advance()&&condition()&&take(STHEN)&&sem_emit(IR_ELSEIF,0);
    case SELSE:return nifs&&advance()&&sem_emit(IR_ELSE,0);
    case SENDIF:if(!nifs)return 0;--nifs;return advance()&&sem_emit(IR_ENDIF,0);
    case SDO:
        if(ndos==MAX_DO||!advance()||!read_number(&v)||!label(v,1)||look!=SNAME||
            (id=find_symbol())<0||SYM(id).extent||!advance()||!take(SEQUALS)||
            !expression(0)||!take(SCOMMA)||!expression(0))return 0;
        if(look==SCOMMA){if(!advance()||!expression(0))return 0;}
        else if(!sem_emit(IR_CONST,1))return 0;
        SYMW(id).defined=1;dots[ndos]=v;
        return sem_emit(IR_DO,(unsigned long)id|((unsigned long)ndos++<<16));
    case SCONTINUE:
        if(!advance())return 0;
        while(ndos&&lab==dots[ndos-1]){
            --ndos;if(!sem_emit(IR_ENDDO,ndos))return 0;
        }
        return 1;
    case SCALL:
        if(!advance()||(id=routine())<0||id==current||!advance()||!sem_emit(IR_CALL,id))return 0;
        return arguments(id,0);
    case SSTOP:return current<0&&advance()&&sem_emit(IR_STOP,0);
    case SRETURN:return current>=0&&advance()&&sem_emit(IR_RETURN,0);
    case SEND:
        if(ndos||nifs||!advance())return 0;
        for(i=0;i<nlabel;i++)if(!(LABEL(i).flags&2))return 0;
        if(current>=0&&ROUT(current).result&&!SYM(nformal).defined)return 0;
        phase=0;return sem_emit(IR_END,0);
    default:return 0;
    }
}
#ifdef F77_OVERLAY
#pragma code-name ("CODE")
#endif
static int lower(void)
{
    unsigned char i;
    nsym=phase=0;
    if(!magic(&tokfile,"F7T1")||!magic(&trcfile,"F7R1")||
       !out_bytes(&irfile,"F7S5",4)||!advance())return 0;
    while(look)if(!statement()||look!=SEOS||!advance())return 0;
    for(i=0;i<nroutine;i++)if(!ROUT(i).defined)return 0;
    return main_seen&&!phase&&sem_emit(IR_EOF,0);
}
#if defined(F77_X80) || defined(F77_BRK32)
int program(int argc,char **argv)
#else
int main(int argc,char **argv)
#endif
{
    volatile int ok;
#ifdef F77_OVERLAY
    if(overlay(0))return pass_error("f77sem: overlay load failed");
#endif
#ifdef NATIVE_PIPE
    char route=0;
    if(argc==5 && (argv[argc-1][0]=='+'||argv[argc-1][0]=='=')&&!argv[argc-1][1])
        route=argv[--argc][0];
#endif
    if(argc!=4)return pass_error("usage: f77sem tokens trace semantic");
    if(!in_open(&tokfile,argv[1]))return pass_error("f77sem: tokens");
    if(!in_open(&trcfile,argv[2])){in_close(&tokfile);return pass_error("f77sem: trace");}
    if(!out_open(&irfile,argv[3])){in_close(&tokfile);in_close(&trcfile);return pass_error("f77sem: output exists or unavailable");}
#ifdef F77_FAR
    fastinit();
    table_cache=fastalloc(512);
    buckets=fastalloc(32*sizeof(unsigned int));
    ok=0;
    if(table_cache&&buckets&&!vol->find("/tmp/f7sym")&&!vol->find("/tmp/f7rout")&&!vol->find("/tmp/f7lab")){
        farinit(1);
        table_open(&sym_store,"/tmp/f7sym",sizeof(Symbol),sym_map,sizeof(sym_map));
        table_open(&routine_store,"/tmp/f7rout",sizeof(Routine),routine_map,sizeof(routine_map));
        table_open(&label_store,"/tmp/f7lab",sizeof(Label),label_map,sizeof(label_map));
        if(!setjmp(table_trap))ok=lower();
        table_close(&sym_store);table_close(&routine_store);table_close(&label_store);
    }else puts80("f77sem: fast arena or scratch unavailable");
#else
    ok=lower();
#endif
    in_close(&tokfile);in_close(&trcfile);
    if(!out_end(&irfile,ok))return pass_error("f77sem: unsupported or invalid semantic construct");
    pass_ok("F77SEM OK");
#ifdef NATIVE_PIPE
    if(route){
        return next_pass("/lib/f77gen",route=='=' ? JOB "s " JOB "g.c =" : JOB "s " JOB "h.c +");
    }
#endif
    return 0;
}
