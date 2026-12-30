/* Pass 4: lower typed postfix IR to K&R C for the existing native PCC
 * frontend/backend. This is a compilation bridge, not an interpreter.
 * All arithmetic is emitted, not executed or constant-folded here.
 * Each expression has a bounded string stack; no full program AST. */
#define F77_SMALLIO
#include "passio.h"
#ifdef F77_OVERLAY
#include "brk32.h"
#endif
#include "semir.h"

#define EXPR_BYTES 256
#define MAX_ARGS 6
#define MAX_ROUTINES 64
/* Compact expression stack. Each live expression occupies only its text.
 * Reserve 256 bytes for expansion at push time; combining consumes the
 * right operand and uses memmove because the strings can overlap. */
#ifdef F77_X80
#include "fastalloc.h"
static char *pool;
static unsigned int pool_size;
#else
static char host_pool[IR_EXPR_DEPTH*EXPR_BYTES];
#define pool host_pool
#define pool_size sizeof(host_pool)
#endif
static char *expr[IR_EXPR_DEPTH];
static unsigned char exprtype[IR_EXPR_DEPTH];
static unsigned int declared;
static unsigned char sptr,phase,metadata[IR_SYMBOLS/2],callargs,loopid,unit,callid,rtypes[MAX_ROUTINES];
static unsigned char formals,result_type;
static unsigned int callactual[MAX_ARGS];
static unsigned char floating[MAX_ROUTINES+1],loops[MAX_ROUTINES+1],pending_temps;
static PassInput semantic;
static PassOutput generated;

static int txt(const char *s)
{
    return out_bytes(&generated,s,(unsigned int)strlen(s));
}
static int read_ir(unsigned long *value)
{
    int op,c,i;
    unsigned long n=0;
    op=in_byte(&semantic);
    if(op<0)return -1;
    for(i=0;i<4;i++){
        c=in_byte(&semantic);
        if(c<0)return -1;
        n|=(unsigned long)c<<(8*i);
    }
    *value=n;
    return op;
}
static void gen_number(char *dest,unsigned long n)
{
    char digits[10];
    unsigned char i=0;
    do{
        digits[i++]='0'+(char)(n%10UL);
        n/=10UL;
    }while(n);
    while(i)*dest++=digits[--i];
    *dest=0;
}
static void slot_name(char *dest,unsigned char routine,unsigned char arg)
{
    *dest++='a';gen_number(dest,routine);
    dest+=strlen(dest);*dest++='_';gen_number(dest,arg);
}
static void result_name(char *dest,unsigned char routine)
{
    *dest++='r';gen_number(dest,routine);
}
static unsigned char vartype(unsigned int id)
{
    unsigned char b=metadata[id>>1];
    return id&1?b>>4:b&15;
}
static void settype(unsigned int id,unsigned char type)
{
    unsigned char *p=&metadata[id>>1];
    if(id&1)*p=(*p&15)|(type<<4);
    else *p=(*p&240)|type;
}
static int name(char *dest,unsigned long id)
{
    if(id>=declared)return 0;
    if(id<formals)slot_name(dest,unit,(unsigned char)id);
    else if(result_type&&id==formals)result_name(dest,unit);
    else {*dest++='v';gen_number(dest,id);}
    return 1;
}
static const char *ctype(unsigned char type)
{
    switch(type){
    case 2:case 3:return "short ";case 4:return "long ";
    case 5:return "float ";case 8:return "double ";
    }
    return 0;
}
/* Read all signatures before emitting C, so forward callers see the
 * typed global argument slots and result cells. Rewind the IR stream. */
static int emit_slots(void)
{
    unsigned long v;
    int op,c;
    unsigned char r=MAX_ROUTINES,type,i;
    char var[10];
    for(i=0;i<4;i++)if(in_byte(&semantic)!="F7S5"[i])return 0;
    while((op=read_ir(&v))>=0){
        if(op==IR_BEGIN)r=MAX_ROUTINES;
        if(op==IR_ROUTINE){
            r=(unsigned char)v;type=(unsigned char)(v>>16);
            if(r>=MAX_ROUTINES|| (type&&!ctype(type)))return 0;
            rtypes[r]=type;
            if(type){
                result_name(var,r);
                if(!txt(ctype(type))||!txt(var)||!txt(";\n"))return 0;
            }
        }else if(op==IR_DECL){
            type=(unsigned char)((v>>IR_TYPE_SHIFT)&15);
            if(type==5||type==8)floating[r]=1;
            if(v&(1UL<<IR_FORMAL_SHIFT)){
                if(r>=MAX_ROUTINES||!ctype(type))return 0;
                slot_name(var,r,(unsigned char)v);
                if(!txt(ctype(type))||!txt(var)||!txt(";\n"))return 0;
            }
        }else if(op==IR_DO){
            i=(unsigned char)(v>>16)+1;
            if(i>loops[r])loops[r]=i;
        }else if(op==IR_FP_CONST){
            floating[r]=1;
            for(i=0;i<(unsigned char)v;i++)if((c=in_byte(&semantic))<0)return 0;
        }else if(op==IR_EOF){
            in_seek(&semantic,0);
            return 1;
        }
    }
    return 0;
}
static int reserve_expr(void)
{
    char *p;
    if(sptr>=IR_EXPR_DEPTH)return 0;
    p=sptr?expr[sptr-1]+strlen(expr[sptr-1])+1:pool;
    if((unsigned int)(p-pool)>pool_size-EXPR_BYTES)return 0;
    expr[sptr]=p;
    return 1;
}
static int push_float(unsigned long v)
{
    unsigned char i,n=(unsigned char)v,t=(unsigned char)(v>>8);
    int c;
    char *s;
    if(!reserve_expr()||n>10||!n||(t!=5&&t!=8))return 0;
    s=expr[sptr];
    for(i=0;i<n;i++){
        c=in_byte(&semantic);
        if(c<0)return 0;
        *s++=c=='D'?'E':(char)c;
    }
    *s=0;exprtype[sptr++]=t;
    return 1;
}
static int push_const(unsigned long value)
{
    if(!reserve_expr()||value>2147483647UL)return 0;
    gen_number(expr[sptr],value);
    exprtype[sptr]=4;strcat(expr[sptr++],"L");
    return 1;
}
static int push_load(unsigned long id)
{
    char var[10];
    if(!reserve_expr()||!name(var,id))return 0;
    strcpy(expr[sptr],"");
    exprtype[sptr]=vartype(id);
    strcat(expr[sptr],var);
    ++sptr;
    return 1;
}
static int binary(const char *op)
{
    char *left,*right;
    unsigned int l,r,n=(unsigned int)strlen(op);
    if(sptr<2)return 0;
    left=expr[sptr-2];right=expr[sptr-1];
    l=(unsigned int)strlen(left);r=(unsigned int)strlen(right);
    if(l+r+n+3>EXPR_BYTES)return 0;
    /* In-place shift, leaving room for '(' before the left operand. */
    memmove(left+l+1+n,right,r);
    memmove(left+1,left,l);
    left[0]='(';memcpy(left+l+1,op,n);
    left[l+r+1+n]=')';left[l+r+2+n]=0;
    --sptr;exprtype[sptr-1]=exprtype[sptr]>exprtype[sptr-1]?exprtype[sptr]:exprtype[sptr-1];
    if(exprtype[sptr-1]<4)exprtype[sptr-1]=4;
    return 1;
}
static int arithmetic(const char *op)
{
    return sptr>=2&&exprtype[sptr-1]!=3&&exprtype[sptr-2]!=3&&binary(op);
}
/* Small literal nonnegative powers. Function calls have already been
 * materialized into result cells, so expansion does not repeat calls. */
static int literal_power(void)
{
    char base[80],*left,*right;
    unsigned char n,i,t;
    unsigned int len;
    if(sptr<2||exprtype[sptr-2]==3||exprtype[sptr-1]!=4)return 0;
    left=expr[sptr-2];right=expr[sptr-1];
    if(right[0]<'0'||right[0]>'8'||right[1]!='L'||right[2])return 0;
    n=right[0]-'0';t=exprtype[sptr-2];len=strlen(left);
    if(len>=sizeof(base)||n*(len+3)+6>=EXPR_BYTES)return 0;
    strcpy(base,left);--sptr;
    if(!n){strcpy(left,t>=5?"1.0":t==2?"1":"1L");return 1;}
    if(n==1)return 1;
    strcpy(left,"(");
    if(t==2||t==4)strcat(left,"1L*");
    for(i=0;i<n;i++){
        if(i)strcat(left,"*");
        strcat(left,"(");strcat(left,base);strcat(left,")");
    }
    strcat(left,")");
    if(t==2)exprtype[sptr-1]=4;
    return 1;
}
static int logical_binary(const char *op,int logical)
{
    if(sptr<2||((exprtype[sptr-1]==3)!=logical)||((exprtype[sptr-2]==3)!=logical))return 0;
    if(!binary(op))return 0;
    exprtype[sptr-1]=3;return 1;
}
static int negate(void)
{
    char *s;
    unsigned int n;
    if(!sptr||exprtype[sptr-1]==3)return 0;
    s=expr[sptr-1];n=(unsigned int)strlen(s);
    if(n+4>EXPR_BYTES)return 0;
    memmove(s+2,s,n+1);
    s[0]='(';s[1]='-';s[n+2]=')';s[n+3]=0;
    return 1;
}
static int num(unsigned long n)
{
    char buf[12];gen_number(buf,n);return txt(buf);
}
static int gen_variable(unsigned long id)
{
    char v[10];
    return name(v,id)&&txt(v);
}
static int temp(const char *prefix,unsigned char n)
{
    return txt(prefix)&&num(n);
}
/* Literal subscripts need no 32-bit subtraction in the native PCC. */
static int literal_index(char *s)
{
    char *p=s;
    unsigned int n=0;
    while(*p>='0'&&*p<='9'&&n<=1024)n=n*10+*p++-'0';
    if(*p!='L'||p[1]||!n||n>1024)return 0;
    gen_number(s,n-1);return 1;
}
static int array_load(unsigned long id)
{
    char v[10],prefix[24],*s;
    unsigned int n;
    if(!sptr||!name(v,id))return 0;
    s=expr[sptr-1];
    strcpy(prefix,"");
    exprtype[sptr-1]=vartype(id);
    strcat(prefix,v);
    if(literal_index(s)){
        strcat(prefix,"[");n=strlen(prefix);
        memmove(s+n,s,strlen(s)+1);memcpy(s,prefix,n);strcat(s,"]");
        return 1;
    }
    strcat(prefix,"[(int)(");
    n=strlen(prefix);
    if(strlen(s)+n+8>=EXPR_BYTES)return 0;
    memmove(s+n,s,strlen(s)+1);memcpy(s,prefix,n);
    strcat(s,"-1L)]");
    return 1;
}
static int read_variable(unsigned long id)
{
    if(id>=declared)return 0;
    return gen_variable(id);
}
/* The overlay is loaded once by the resident driver; data stays resident. */
#ifdef F77_OVERLAY
#pragma code-name ("OV0")
#endif
static int translate(void)
{
    const char *m="F7S5";
    unsigned char i,type,u;
    unsigned int id;
    unsigned long value;
    int op;
    char var[10];
    sptr=declared=phase=0;
    if(!emit_slots())return 0;
    for(i=0;i<4;i++)if(in_byte(&semantic)!=m[i])return 0;
    while((op=read_ir(&value))>=0){
        u=unit==255?MAX_ROUTINES:unit;
        if(pending_temps&&op!=IR_DECL){
            if(floating[u]&&!txt("double fpd;\n"))return 0;
            if(!txt("long fpval;\n"))return 0;
            for(i=0;i<loops[u];i++){
                if(!txt("long ")||!temp("dl",i)||!txt(",")||!temp("ds",i)||!txt(";\n"))return 0;
            }
            pending_temps=0;
        }
        if(!phase&&op!=IR_BEGIN&&op!=IR_ROUTINE&&op!=IR_EOF)return 0;
        switch(op){
        case IR_BEGIN:
            if(phase||!txt("int main()\n"))return 0;
            phase=1;declared=0;unit=255;formals=result_type=0;break;
        case IR_ROUTINE:
            unit=(unsigned char)value;formals=(unsigned char)(value>>8);result_type=(unsigned char)(value>>16);
            if(phase||unit>=MAX_ROUTINES||!txt("int s")||!num(unit)||!txt("()\n"))return 0;
            phase=1;declared=0;break;
        case IR_BODY:
            if(phase!=1||!txt("{\n"))return 0;
            pending_temps=1;phase=2;break;
        case IR_DECL:
            id=(unsigned int)(value&IR_ID_MASK);type=(unsigned char)((value>>IR_TYPE_SHIFT)&15);
            if(sptr||id!=declared||declared>=IR_SYMBOLS||!ctype(type))return 0;
            ++declared;settype(id,type);
            if(value&(3UL<<IR_FORMAL_SHIFT))break;
            if(!name(var,id)||!txt(ctype(type))||!txt(var))return 0;
            if((value>>16)&&!(value&IR_STATIC)){if(!txt("[")||!num(value>>16)||!txt("]"))return 0;}
            if(!txt(";\n"))return 0;
            break;
        case IR_CONST: if(!push_const(value))return 0;break;
        case IR_FP_CONST:if(!push_float(value))return 0;break;
        case IR_INTRINSIC:
            if(value==1){
                if(!sptr||exprtype[sptr-1]!=2||strlen(expr[sptr-1])+9>=EXPR_BYTES)return 0;
                memmove(expr[sptr-1]+7,expr[sptr-1],strlen(expr[sptr-1])+1);
                memcpy(expr[sptr-1],"f77abs(",7);strcat(expr[sptr-1],")");
            }else if(value==2){
                if(sptr<2||exprtype[sptr-1]!=2||exprtype[sptr-2]!=2||
                   strlen(expr[sptr-1])+strlen(expr[sptr-2])+10>=EXPR_BYTES)return 0;
                {
                    char *left=expr[sptr-2],*right=expr[sptr-1];
                    unsigned int l=strlen(left),r=strlen(right);
                    memmove(left+8+l,right,r);
                    memmove(left+7,left,l);
                    memcpy(left,"f77mod(",7);
                    left[7+l]=',';left[8+l+r]=')';left[9+l+r]=0;
                    --sptr;
                }
            }else return 0;
            break;
        case IR_LOAD: if(!push_load(value))return 0;break;
        case IR_ALOAD:if(!array_load(value))return 0;break;
        case IR_ADD: if(!arithmetic("+"))return 0;break;
        case IR_SUB: if(!arithmetic("-"))return 0;break;
        case IR_MUL: if(!arithmetic("*"))return 0;break;
        case IR_DIV: if(!arithmetic("/"))return 0;break;
        case IR_EQ:if(!logical_binary("==",0))return 0;break;
        case IR_NE:if(!logical_binary("!=",0))return 0;break;
        case IR_LT:if(!logical_binary("<",0))return 0;break;
        case IR_LE:if(!logical_binary("<=",0))return 0;break;
        case IR_GT:if(!logical_binary(">",0))return 0;break;
        case IR_GE:if(!logical_binary(">=",0))return 0;break;
        case IR_POWER:if(!literal_power())return 0;break;
        case IR_BOOL:
            if(value>1||!reserve_expr())return 0;
            strcpy(expr[sptr],value?"1":"0");exprtype[sptr++]=3;break;
        case IR_NOT:
            if(!sptr||exprtype[sptr-1]!=3||strlen(expr[sptr-1])+4>EXPR_BYTES)return 0;
            memmove(expr[sptr-1]+2,expr[sptr-1],strlen(expr[sptr-1])+1);
            memcpy(expr[sptr-1],"(!",2);strcat(expr[sptr-1],")");break;
        case IR_AND:if(!logical_binary("&&",1))return 0;break;
        case IR_OR:if(!logical_binary("||",1))return 0;break;
        case IR_EQV:if(!logical_binary("==",1))return 0;break;
        case IR_NEQV:if(!logical_binary("!=",1))return 0;break;
        case IR_NEG: if(!negate())return 0;break;
        case IR_STORE:
            if(sptr!=1||value>=declared||(vartype((unsigned int)value)==3)!=(exprtype[0]==3)||!gen_variable(value)||!txt("=")||!txt(expr[0])||!txt(";\n"))return 0;
            sptr=0;break;
        case IR_ASTORE:
            if(sptr!=2||value>=declared||(vartype((unsigned int)value)==3)!=(exprtype[1]==3)||!gen_variable(value))return 0;
            if(literal_index(expr[0])){
                if(!txt("[")||!txt(expr[0])||!txt("]="))return 0;
            }else if(!txt("[(int)(")||!txt(expr[0])||!txt("-1L)]="))return 0;
            if(!txt(expr[1])||!txt(";\n"))return 0;
            sptr=0;break;
        case IR_PRINT:
            if(sptr!=1)return 0;
            if(exprtype[0]==3){
                if(!txt("if(")||!txt(expr[0])||!txt(")fiochar(84);else fiochar(70);fiochar(10);\n"))return 0;
            }else if(exprtype[0]==2){
                if(!txt("fprint2(")||!txt(expr[0])||!txt(");\n"))return 0;
            }else if(exprtype[0]==5||exprtype[0]==8){
                if(!txt("fpd=")||!txt(expr[0])||!txt(";\nfpval=(long)(fpd*1000.0);\nfprint3(fpval);\n"))return 0;
            }else if(!txt("fpval=")||!txt(expr[0])||!txt(";\nfprint(fpval);\n"))return 0;
            sptr=0;break;
        case IR_LABEL:if(!txt("l")||!num(value)||!txt(": ;\n"))return 0;break;
        case IR_GOTO:if(!txt("goto l")||!num(value)||!txt(";\n"))return 0;break;
        case IR_IF:case IR_ELSEIF:
            if(op==IR_ELSEIF&&!txt("}else "))return 0;
            if(sptr!=1||exprtype[0]!=3||!txt("if(")||!txt(expr[0])||!txt("){\n"))return 0;
            sptr=0;break;
        case IR_ELSE:if(!txt("}else{\n"))return 0;break;
        case IR_ENDIF:case IR_ENDDO:if(!txt("}\n"))return 0;break;
        case IR_DO:
            id=(unsigned int)(value&IR_ID_MASK);loopid=(unsigned char)(value>>16);
            if(sptr!=3||loopid>=4||!temp("dl",loopid)||!txt("=")||!txt(expr[1])||
               !txt(";\n")||!temp("ds",loopid)||!txt("=")||!txt(expr[2])||!txt(";\nfor(")||
               !gen_variable(id)||!txt("=")||!txt(expr[0])||!txt(";(")||
               !temp("ds",loopid)||!txt(">0L&&")||!read_variable(id)||!txt("<=")||!temp("dl",loopid)||
               !txt(")||(")||!temp("ds",loopid)||!txt("<0L&&")||!read_variable(id)||!txt(">=")||
               !temp("dl",loopid)||!txt(");")||!gen_variable(id)||!txt("=")||!read_variable(id)||
               !txt("+")||!temp("ds",loopid)||!txt("){\n"))return 0;
            sptr=0;break;
        case IR_CALL:case IR_FCALL:
            callargs=0;callid=(unsigned char)value;
            if(callid>=MAX_ROUTINES)return 0;
            break;
        case IR_ARG:
            id=(unsigned int)(value&IR_ID_MASK);
            if(callargs>=MAX_ARGS||!name(var,id))return 0;
            callactual[callargs]=id;
            if(value>>16){
                char slot[10];
                slot_name(slot,callid,callargs);
                if(!txt(slot)||!txt("=")||!txt(var)||!txt(";\n"))return 0;
            }
            ++callargs;break;
        case IR_CALLEND:case IR_FCALLEND:
            if(!txt("s")||!num(callid)||!txt("();\n"))return 0;
            for(i=0;i<callargs;i++){
                if(!name(var,callactual[i]))return 0;
                if(!txt(var)||!txt("="))return 0;
                slot_name(var,callid,i);
                if(!txt(var)||!txt(";\n"))return 0;
            }
            if(op==IR_FCALLEND){
                if(!reserve_expr()||!rtypes[callid])return 0;
                result_name(expr[sptr],callid);
                exprtype[sptr++]=rtypes[callid];
            }
            break;
        case IR_STOP:case IR_RETURN:if(!txt("return 0;\n"))return 0;break;
        case IR_END:
            if(sptr||!txt("return 0;\n}\n"))return 0;
            phase=0;break;
        case IR_EOF:return !phase&&!sptr&&!value&&in_byte(&semantic)==-1;
        default:return 0;
        }
    }
    return 0;
}
#ifdef F77_OVERLAY
#pragma code-name ("CODE")
#endif
#if defined(F77_X80) || defined(F77_BRK32)
int program(int argc,char **argv)
#else
int main(int argc,char **argv)
#endif
{
    int ok;
#ifdef F77_OVERLAY
    if(overlay(0))return pass_error("f77gen: overlay load failed");
#endif
#ifdef NATIVE_PIPE
    char route=0;
    if(argc==4 && (argv[argc-1][0]=='+'||argv[argc-1][0]=='=')&&!argv[argc-1][1])
        route=argv[--argc][0];
#endif
    if(argc!=3)return pass_error("usage: f77gen semantic generated.c");
    if(!in_open(&semantic,argv[1]))return pass_error("f77gen: input");
    if(!out_open(&generated,argv[2])){in_close(&semantic);return pass_error("f77gen: output exists or unavailable");}
#ifdef F77_X80
    fastinit();
    pool_size=0xc000u-fastmark();
    pool=fastalloc(pool_size);
    ok=pool!=0&&pool_size>=EXPR_BYTES&&translate();
#else
    ok=translate();
#endif
    in_close(&semantic);
    if(!out_end(&generated,ok))return pass_error("f77gen: invalid IR or expression/spool limit");
    pass_ok("F77GEN OK");
#ifdef NATIVE_PIPE
    if(route){
        if(route=='+')return next_pass("/lib/f77static",JOB "s " JOB "h.c " JOB "g.c");
    }
#endif
    return 0;
}
